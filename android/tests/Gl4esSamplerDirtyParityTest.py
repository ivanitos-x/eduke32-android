"""Generate host C regressions using real GL4ES code, synthetic GLES state only. Compile both generated C files with a C compiler and execute; no Android device needed."""
from pathlib import Path
import argparse,re,subprocess
parser=argparse.ArgumentParser(description="Generate standalone host mocks from actual GL4ES sampler and realization functions")
parser.add_argument("--output",required=True,type=Path)
parser.add_argument("--baseline",default="9b5af4251682419a3ee8f4e6b63d23051621602c")
a=parser.parse_args();root=Path(__file__).resolve().parents[2];a.output.mkdir(parents=True,exist_ok=True)
source_path="android/third_party/gl4es/src/gl/samplers.c"
s=subprocess.check_output(["git","show",a.baseline+":"+source_path],cwd=root,text=True)
current=(root/source_path).read_text();t=(root/"android/third_party/gl4es/src/gl/texture_params.c").read_text()
def fn(src,name):
 start=re.search(r'^\w[^\n]*\b'+name+r'\([^\n]*\)\s*\{',src,re.M).start();beg=src.index('{',start);depth=1;i=beg+1
 while depth:
  depth+=(src[i]=='{')-(src[i]=='}');i+=1
 return src[start:i]
parts=[fn(s,n) for n in ('gl4es_glBindSampler','samplerParameterfv','gl4es_glSamplerParameteri')]+[fn(t,n) for n in ('is_mipmap_needed','get_texture_min_filter','get_texture_wrap','get_texture_wrap_s','get_texture_wrap_t','realize_1texture','realize_textures')]
body='\n\n'.join(parts)
# All GL tokens referenced by active branch, enums don't need literal real values for this mock.
tokens=sorted(set(re.findall(r'\bGL_[A-Z0-9_]+\b',body)))
constants='\n'.join(f'#define {n} {i+10}' for i,n in enumerate(tokens))
header='''#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef unsigned int GLenum,GLuint; typedef int GLint; typedef float GLfloat;
#define MAX_TEX 4
#define DBG(a)
#define LOAD_GLES(a)
#define LOAD_GLES2_OR_OES(a)
#define glTexParameteri_ARG_EXPAND GLenum target, GLenum pname, GLint param
#define ENABLED_TEX2D 0
#define ENABLED_TEX1D 1
#define ENABLED_TEX3D 2
#define ENABLED_TEXTURE_RECTANGLE 3
#define ENABLED_CUBE_MAP 4
#define IS_TEX3D(x) 0
#define IS_TEXTURE_RECTANGLE(x) 0
#define IS_TEX2D(x) 1
#define IS_TEX1D(x) 0
#define IS_CUBE_MAP(x) 0
#define map_tex_target(x) (x)
#define to_target(x) GL_TEXTURE_2D
'''+constants+'''
typedef struct {GLuint glname; GLenum min_filter,mag_filter,wrap_s,wrap_t,wrap_r,compare,func; GLfloat min_lod,max_lod,border_color[4];} glsampler_t;
typedef struct {GLuint glname; int valid,type,npot,mipmap_auto,mipmap_need,mipmap_done,compressed; glsampler_t sampler,actual;} gltexture_t;
struct HardExt {int maxtex,esversion,npot;} hardext={MAX_TEX,2,3};
struct Globals {int automipmap,forcenpot,defaultwrap;} globals4es={0,0,0};
struct Hardware {int active;} hardware;
struct State {int bound_changed; struct {int texture[MAX_TEX];} enable; struct {int active;gltexture_t* bound[MAX_TEX][5];} texture; struct {glsampler_t* sampler[MAX_TEX];} samplers; struct Hardware* gleshard; GLuint actual_tex2d[MAX_TEX];} st,*glstate=&st;
static glsampler_t shared,other;
static gltexture_t tex[MAX_TEX];
static GLenum gpu_min[MAX_TEX],gpu_mag[MAX_TEX]; static int gpu_unit,visits[MAX_TEX],errors;
static glsampler_t* find_sampler(GLuint id){return id==1?&shared:id==2?&other:NULL;}
static void noerrorShim(void){} static void errorShim(GLenum e){++errors;}
static GLenum minmag_float(GLenum a){assert(0);return a;} static GLenum minmag_forcenpot(GLenum a){assert(0);return a;}
static void gles_glActiveTexture(GLenum unit){gpu_unit=(int)(unit-GL_TEXTURE0);assert(gpu_unit>=0&&gpu_unit<MAX_TEX);}
static void gles_glBindTexture(GLenum target,GLuint id){assert(target==GL_TEXTURE_2D);assert(id==tex[gpu_unit].glname);}
#if defined(GL_ACTIVE_TEXTURE) && defined(GL_TEXTURE_BINDING_2D)
static void gles_glGetIntegerv(GLenum pname,GLint *value){
    assert(pname==GL_ACTIVE_TEXTURE||pname==GL_TEXTURE_BINDING_2D);
    *value=(pname==GL_ACTIVE_TEXTURE)?GL_TEXTURE0+gpu_unit:tex[gpu_unit].glname;
}
#endif
static void gles_glGenerateMipmap(GLenum target){assert(0);}
void gles_glTexParameteri(GLenum target,GLenum pname,GLint value){assert(target==GL_TEXTURE_2D);if(pname==GL_TEXTURE_MIN_FILTER){gpu_min[gpu_unit]=value;visits[gpu_unit]++;}if(pname==GL_TEXTURE_MAG_FILTER)gpu_mag[gpu_unit]=value;}
void realize_textures(int drawing);
int samplerParameterfv(glsampler_t*,GLenum,const GLfloat*);
'''
main=r'''
int main(void){
 glstate->gleshard=&hardware;
 for(int i=0;i<MAX_TEX;i++){tex[i].glname=i+10;tex[i].valid=1;tex[i].mipmap_done=1;tex[i].sampler.min_filter=GL_NEAREST;tex[i].sampler.mag_filter=GL_NEAREST;tex[i].sampler.wrap_s=tex[i].sampler.wrap_t=GL_CLAMP_TO_EDGE;glstate->texture.bound[i][0]=&tex[i];}
 shared.glname=1;other.glname=2;
 shared.min_filter=GL_NEAREST_MIPMAP_LINEAR;shared.mag_filter=GL_LINEAR;shared.wrap_s=shared.wrap_t=GL_CLAMP_TO_EDGE;
 other.min_filter=other.mag_filter=GL_NEAREST;other.wrap_s=other.wrap_t=GL_CLAMP_TO_EDGE;
 gl4es_glBindSampler(0,2);gl4es_glBindSampler(1,1);gl4es_glBindSampler(3,1);realize_textures(1);
 assert(glstate->bound_changed==0&&gpu_min[1]==GL_NEAREST_MIPMAP_LINEAR&&gpu_min[3]==GL_NEAREST_MIPMAP_LINEAR);
 gl4es_glSamplerParameteri(1,GL_TEXTURE_MIN_FILTER,GL_NEAREST);gl4es_glSamplerParameteri(1,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 printf("after mutation dirty=%d expected=%d\n",glstate->bound_changed,4);realize_textures(1);
 int stale=(gpu_min[1]!=GL_NEAREST||gpu_min[3]!=GL_NEAREST||gpu_mag[1]!=GL_NEAREST||gpu_mag[3]!=GL_NEAREST);
 printf("after draw stale=%d, unit0 unaffected=%d, unit1 nearest=%d, unit3 nearest=%d\n",stale,gpu_min[0]==GL_NEAREST,gpu_min[1]==GL_NEAREST,gpu_min[3]==GL_NEAREST);
 gl4es_glBindSampler(3,1);realize_textures(1);assert(gpu_min[1]==GL_NEAREST&&gpu_min[3]==GL_NEAREST);
 printf("binding same sampler restores state: yes\n");
 #ifdef FIXED
 assert(!stale);
 GLenum modes[]={GL_NEAREST,GL_LINEAR,GL_NEAREST_MIPMAP_NEAREST,GL_LINEAR_MIPMAP_NEAREST,GL_NEAREST_MIPMAP_LINEAR,GL_LINEAR_MIPMAP_LINEAR};
 GLenum mags[]={GL_NEAREST,GL_LINEAR,GL_NEAREST,GL_LINEAR,GL_NEAREST,GL_LINEAR};
 for(int from=0;from<6;from++)for(int to=0;to<6;to++){
  gl4es_glSamplerParameteri(1,GL_TEXTURE_MIN_FILTER,modes[from]);gl4es_glSamplerParameteri(1,GL_TEXTURE_MAG_FILTER,mags[from]);realize_textures(1);assert(gpu_min[1]==modes[from]&&gpu_min[3]==modes[from]);
  gl4es_glSamplerParameteri(1,GL_TEXTURE_MIN_FILTER,modes[to]);gl4es_glSamplerParameteri(1,GL_TEXTURE_MAG_FILTER,mags[to]);realize_textures(1);assert(gpu_min[1]==modes[to]&&gpu_min[3]==modes[to]&&gpu_mag[1]==mags[to]&&gpu_mag[3]==mags[to]&&gpu_min[0]==GL_NEAREST);
 }
 printf("all 36 mode transitions PASS\n");
glstate->bound_changed=3;gl4es_glSamplerParameteri(2,GL_TEXTURE_MIN_FILTER,GL_LINEAR);assert(glstate->bound_changed==3);realize_textures(1);assert(gpu_min[0]==GL_LINEAR);gl4es_glSamplerParameteri(1,GL_TEXTURE_MIN_FILTER,123456);assert(glstate->bound_changed==0&&errors==1);
 GLfloat embedded=GL_LINEAR;assert(samplerParameterfv(&tex[2].sampler,GL_TEXTURE_MIN_FILTER,&embedded));assert(glstate->bound_changed==0);
 #else
 assert(stale);
 #endif
 return 0;
}
'''
(a.output/'sampler-baseline.c').write_text(header+body+main,encoding='utf-8')
original=fn(s,"samplerParameterfv");candidate=fn(current,"samplerParameterfv")
(a.output/"sampler-fixed.c").write_text("#define FIXED\n"+header+body.replace(original,candidate)+main,encoding="utf-8")
