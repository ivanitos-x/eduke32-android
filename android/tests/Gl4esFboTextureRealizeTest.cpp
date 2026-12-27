
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <array>
#include <unordered_map>
#include <cstdint>
using GLenum=unsigned;using GLuint=unsigned;using GLint=int;
enum {GL_INVALID_OPERATION=0x502,GL_TEXTURE0=0x84c0,GL_TEXTURE_2D=0xde1,GL_ACTIVE_TEXTURE=0x84e0,GL_TEXTURE_BINDING_2D=0x8069,GL_TEXTURE_MIN_FILTER=0x2801,GL_TEXTURE_MAG_FILTER=0x2800,GL_TEXTURE_WRAP_S=0x2802,GL_TEXTURE_WRAP_T=0x2803,GL_NEAREST=0x2600,GL_LINEAR=0x2601,GL_NEAREST_MIPMAP_LINEAR=0x2702,GL_CLAMP_TO_EDGE=0x812f,GL_REPEAT=0x2901};
enum {MAX_TEX=4,ENABLED_TEX2D=0,ENABLED_TEXTURE_LAST=1};
struct glsampler_t {GLenum min_filter=GL_NEAREST,mag_filter=GL_NEAREST,wrap_s=GL_CLAMP_TO_EDGE,wrap_t=GL_CLAMP_TO_EDGE;};
struct gltexture_t {GLuint glname;glsampler_t sampler;glsampler_t actual;};
struct GLES {int active=0;} hardware;
struct State {GLES *gleshard=&hardware;int bound_changed=2;struct{gltexture_t *bound[MAX_TEX][ENABLED_TEXTURE_LAST];}texture;GLuint actual_tex2d[MAX_TEX];} state{},*glstate=&state;
#define DBG(...)
#define LOAD_GLES(...)
#define glTexParameteri_ARG_EXPAND GLenum target, GLenum pname, GLint param
struct Backend {std::array<GLuint,MAX_TEX> bound={11,22,33,44};int active=0;std::unordered_map<GLuint,glsampler_t> params;} driver;
int flushes=0,temporaryBinds=0;
void errorShim(GLenum){ assert(false); }
void gles_glActiveTexture(GLenum t){driver.active=int(t-GL_TEXTURE0);}
void gles_glBindTexture(GLenum t,GLuint id){assert(t==GL_TEXTURE_2D);++temporaryBinds;driver.bound[driver.active]=id;}
void gles_glGetIntegerv(GLenum pname,GLint*p){if(pname==GL_ACTIVE_TEXTURE)*p=GL_TEXTURE0+driver.active;else if(pname==GL_TEXTURE_BINDING_2D)*p=driver.bound[driver.active];else assert(false);}
void gles_glTexParameteri(GLenum target,GLenum p,GLint v){assert(target==GL_TEXTURE_2D);auto &x=driver.params[driver.bound[driver.active]];switch(p){case GL_TEXTURE_MIN_FILTER:x.min_filter=v;break;case GL_TEXTURE_MAG_FILTER:x.mag_filter=v;break;case GL_TEXTURE_WRAP_S:x.wrap_s=v;break;case GL_TEXTURE_WRAP_T:x.wrap_t=v;break;default:assert(false);}}
GLenum get_texture_min_filter(gltexture_t*,glsampler_t*s){return s->min_filter;}
GLenum get_texture_wrap_s(gltexture_t*,glsampler_t*s){return s->wrap_s;}
GLenum get_texture_wrap_t(gltexture_t*,glsampler_t*s){return s->wrap_t;}
// A deferred dirty unit differs from initial physical unit. The production
// realize_textures path has precisely this effect (moves hardware active).
void realize_textures(int drawing){assert(drawing==0);++flushes;if(!glstate->bound_changed)return;glstate->gleshard->active=1;gles_glActiveTexture(GL_TEXTURE0+1);gles_glBindTexture(GL_TEXTURE_2D,glstate->texture.bound[1][0]->glname);glstate->actual_tex2d[1]=driver.bound[1];glstate->bound_changed=0;}
#ifdef FIXED
#include "realize_new.inc"
#else
#include "realize_old.inc"
#endif
int main(){
    gltexture_t old0{11,{},{}}, old1{55,{},{}}, old2{33,{},{}}, old3{44,{},{}}, mirror{99,{}, {GL_NEAREST_MIPMAP_LINEAR,GL_LINEAR,GL_REPEAT,GL_REPEAT}};
    state.texture.bound[0][0]=&old0;state.texture.bound[1][0]=&old1;state.texture.bound[2][0]=&old2;state.texture.bound[3][0]=&old3;
    for(int i=0;i<4;i++) state.actual_tex2d[i]=driver.bound[i];
    driver.params[11]={GL_LINEAR,GL_LINEAR,GL_REPEAT,GL_REPEAT};driver.params[55]={GL_LINEAR,GL_LINEAR,GL_REPEAT,GL_REPEAT};driver.params[99]=mirror.actual;
    auto oldParams=driver.params[11];
    realize_1texture(GL_TEXTURE_2D,-1,&mirror,nullptr);
    bool corrupt=(driver.bound[1]!=55 || driver.params[99].min_filter!=GL_NEAREST || driver.params[11].min_filter!=oldParams.min_filter);
    printf("corrupt=%d backend1=%u cached1=%u mirrorMin=%x cachedMirrorMin=%x old0Min=%x flushes=%d\n",corrupt,driver.bound[1],state.actual_tex2d[1],driver.params[99].min_filter,mirror.actual.min_filter,driver.params[11].min_filter,flushes);
#ifdef FIXED
    assert(!corrupt);assert(driver.bound[0]==11 && driver.bound[1]==55 && driver.bound[2]==33 && driver.bound[3]==44);assert(driver.params[99].mag_filter==GL_NEAREST&&driver.params[99].wrap_s==GL_CLAMP_TO_EDGE&&driver.params[99].wrap_t==GL_CLAMP_TO_EDGE);assert(state.actual_tex2d[1]==driver.bound[1]); assert(driver.active==hardware.active);
    // No dirty work: physical and cached active units can diverge after raw
    // GLES FBO operations. Restore the observed physical binding, reconcile
    // the cache, and mark the mismatched logical unit for next draw.
    state.bound_changed=0;driver.active=3;hardware.active=1;driver.bound[3]=88;state.actual_tex2d[3]=44;
    realize_1texture(GL_TEXTURE_2D,-1,&mirror,nullptr);
    assert(driver.active==3&&hardware.active==3&&driver.bound[3]==88&&state.actual_tex2d[3]==88&&state.bound_changed==4);
    // The same texture may be bound for a draw using a different sampler;
    // its unit must be dirtied after forcibly establishing FBO parameters.
    state.bound_changed=0;driver.active=1;hardware.active=1;
    state.texture.bound[2][0]=&mirror;state.actual_tex2d[2]=driver.bound[2]=mirror.glname;
    realize_1texture(GL_TEXTURE_2D,-1,&mirror,nullptr);
    assert(state.bound_changed==3&&driver.bound[2]==mirror.glname&&driver.bound[1]==55);
    // Regular sampler realization should never take the temporary FBO path.
    glsampler_t filtered={GL_LINEAR,GL_LINEAR,GL_CLAMP_TO_EDGE,GL_CLAMP_TO_EDGE};
    int beforeFlushes=flushes;
    realize_1texture(GL_TEXTURE_2D,2,&mirror,&filtered);
    assert(flushes==beforeFlushes&&driver.active==2&&driver.params[99].min_filter==GL_LINEAR);
    puts("PASS FBO actual binding restore, stale hardware cache repair, sampler dirty propagation, normal drawing branch unchanged");

#else
    assert(corrupt);
#endif
}
