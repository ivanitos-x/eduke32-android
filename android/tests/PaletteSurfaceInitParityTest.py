"""Cold Classic GLES setup exact parity, typed GL mocks and independent owners."""
from pathlib import Path
import subprocess,sys,tempfile,hashlib
root=Path(__file__).resolve().parents[2]
compiler=sys.argv[1] if len(sys.argv)>1 else 'cl'
ref=subprocess.check_output(['git','show','d05f83ab66733764bae2639049ed53c57674ac0d:source/build/src/glsurface_android.inc'],cwd=root).decode().replace('\r\n','\n')
new=(root/'source/build/src/glsurface_android.inc').read_text()
start='void glsurface_blitBuffer()'
assert ref[ref.index(start):] == new[new.index(start):], 'hot palette blit changed'
assert ref[ref.index('#ifdef EDUKE_ANDROID_VOIDSW'):ref.index(start)] == new[new.index('#ifdef EDUKE_ANDROID_VOIDSW'):new.index(start)], 'destroy or loss state changed'
with tempfile.TemporaryDirectory(prefix='palette-init-') as t:
    w=Path(t)
    (w/'compat.h').write_text(r'''
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstddef>
#define Bstrncmp std::strncmp
#define Bstrstr std::strstr
#define Bmemcpy std::memcpy
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
void* testAlloc(int,int);
void testFree(void*);
#define Xcalloc(a,b) testAlloc(a,b)
#define DO_FREE_AND_NULL(p) do {testFree(p);p=nullptr;} while(0)
''')
    (w/'sdl_inc.h').write_text('enum {SDL_LOG_CATEGORY_RENDER=1};\nvoid *SDL_GL_GetProcAddress(const char *);\nvoid SDL_LogError(int,const char*,...);\n')
    for name,src in [('original',ref),('candidate',new)]:
        (w/(name+'.inc')).write_text(src[:src.index(start)])
    owner_template=r'''
#include "compat.h"
#include "glad/glad.h"
#define EDUKE_ANDROID_VOIDSW 1
@SHARED@
#define glsurface_initialize @OWNER@_init
#define glsurface_destroy @OWNER@_destroy
#define glsurface_setPalette @OWNER@_setPalette
#define glsurface_getBuffer @OWNER@_getBuffer
#define glsurface_getBufferResolution @OWNER@_getResolution
#define glsurface_androidReady @OWNER@_ready
#define glsurface_refresh @OWNER@_refresh
#define SW_ForgetLostPaletteGL @OWNER@_forget
struct vec2_t{int x,y;};
extern unsigned char curpalettefaded[1024];
void glsurface_destroy();
void glsurface_setPalette(void*);
#include "@BODY@.inc"
#include <cstdio>
void @OWNER@_snapshot(FILE *out) {
    fprintf(out,"resources=%u,%u,%u,%u,%u correction=%d size=%d,%d pixels=%d palette=%d optional=%d%d%d\\n",
        program,quad,vertexArray,textures[0],textures[1],correction,resolution.x,resolution.y,
        pixels!=nullptr,paletteDirty,gles.BindVertexArray!=nullptr,gles.GenVertexArrays!=nullptr,gles.DeleteVertexArrays!=nullptr);
}
'''.replace('\\\\n','\\n')
    driver=w/'driver.cpp'
    driver.write_text(r'''
#include "compat.h"
#include "glad/glad.h"
#include <cassert>
#include <cstdio>
#include <cstdarg>
#include <string>
#include <initializer_list>
struct vec2_t{int x,y;};
bool A_init(vec2_t);bool B_init(vec2_t);void A_destroy();void B_destroy();
void A_forget();void B_forget();void A_snapshot(FILE*);void B_snapshot(FILE*);
unsigned char curpalettefaded[1024];
FILE *trace;
int mandatory,missing,shaderFailure,compileCount,linkFail,optionalMissing,vaoZero,context;
char const *version,*extensions;
unsigned nextId,currentProgram,currentBuffer,currentTexture,currentArray;
void log(const char *fmt,...){va_list a;va_start(a,fmt);vfprintf(trace,fmt,a);va_end(a);fprintf(trace,"\n");}
void* testAlloc(int a,int b){log("allocate %d %d",a,b);return calloc(a,b);}
void testFree(void *p){log("free %d",p!=nullptr);free(p);}
void SDL_LogError(int category,const char*fmt,...){log("error %d",category);va_list a;va_start(a,fmt);vfprintf(trace,fmt,a);va_end(a);fputc('\n',trace);}
void APIENTRY Dummy(){}
void APIENTRY BindBuffer(GLenum a,GLuint b){log("BindBuffer %u %u",a,b);currentBuffer=b;}
void APIENTRY BindTexture(GLenum a,GLuint b){log("BindTexture %u %u",a,b);currentTexture=b;}
void APIENTRY BindVertexArray(GLuint a){log("BindVertexArray %u",a);currentArray=a;}
void APIENTRY UseProgram(GLuint a){log("UseProgram %u",a);currentProgram=a;}
void APIENTRY AttachShader(GLuint a,GLuint b){log("AttachShader %u %u",a,b);}
void APIENTRY BindAttribLocation(GLuint a,GLuint b,const GLchar*c){log("BindAttribLocation %u %u %s",a,b,c);}
void APIENTRY BufferData(GLenum a,GLsizeiptr b,const void *p,GLenum u){log("BufferData %u %lld %u",a,(long long)b,u); fwrite(p,1,b,trace);fputc('\n',trace);}
void APIENTRY CompileShader(GLuint a){log("CompileShader %u",a);++compileCount;}
GLuint APIENTRY CreateProgram(){log("CreateProgram");return ++nextId;}
GLuint APIENTRY CreateShader(GLenum a){log("CreateShader %u",a);return ++nextId;}
void APIENTRY DeleteBuffers(GLsizei n,const GLuint *p){for(int i=0;i<n;++i)log("DeleteBuffers %u",p[i]);}
void APIENTRY DeleteTextures(GLsizei n,const GLuint *p){for(int i=0;i<n;++i)log("DeleteTextures %u",p[i]);}
void APIENTRY DeleteVertexArrays(GLsizei n,const GLuint *p){for(int i=0;i<n;++i)log("DeleteVertexArrays %u",p[i]);}
void APIENTRY DeleteProgram(GLuint a){log("DeleteProgram %u",a);}
void APIENTRY DeleteShader(GLuint a){log("DeleteShader %u",a);}
void APIENTRY EnableVertexAttribArray(GLuint a){log("EnableVertexAttribArray %u",a);}
void APIENTRY GenBuffers(GLsizei n,GLuint *p){for(int i=0;i<n;++i){p[i]=++nextId;log("GenBuffers %u",p[i]);}}
void APIENTRY GenTextures(GLsizei n,GLuint *p){for(int i=0;i<n;++i){p[i]=++nextId;log("GenTextures %u",p[i]);}}
void APIENTRY GenVertexArrays(GLsizei n,GLuint *p){for(int i=0;i<n;++i){p[i]=vaoZero?0:++nextId;log("GenVertexArrays %u",p[i]);}}
const GLubyte* APIENTRY GetString(GLenum x){log("GetString %u",x);return (const GLubyte*)(x==GL_VERSION?version:extensions);}
void APIENTRY GetIntegerv(GLenum x,GLint *p){
    switch(x){case GL_CURRENT_PROGRAM:*p=currentProgram;break;case GL_ARRAY_BUFFER_BINDING:*p=currentBuffer;break;
        case GL_TEXTURE_BINDING_2D:*p=currentTexture;break;case GL_VERTEX_ARRAY_BINDING:*p=currentArray;break;
        default:assert(false);}
    log("GetInteger %u %d",x,*p);
}
void APIENTRY GetShaderiv(GLuint a,GLenum x,GLint *p){assert(x==GL_COMPILE_STATUS);*p=(compileCount!=shaderFailure);log("GetShaderiv %u %u %d",a,x,*p);}
void APIENTRY GetProgramiv(GLuint a,GLenum x,GLint *p){assert(x==GL_LINK_STATUS);*p=!linkFail;log("GetProgramiv %u %u %d",a,x,*p);}
void APIENTRY GetShaderInfoLog(GLuint a,GLsizei n,GLsizei*,GLchar*p){log("GetShaderInfoLog %u %d",a,n);strcpy(p,"shader-failure");}
void APIENTRY GetProgramInfoLog(GLuint a,GLsizei n,GLsizei*,GLchar*p){log("GetProgramInfoLog %u %d",a,n);strcpy(p,"program-failure");}
GLint APIENTRY GetUniformLocation(GLuint a,const GLchar *p){log("GetUniformLocation %u %s",a,p);return !strcmp(p,"indices")?3:!strcmp(p,"colors")?4:5;}
void APIENTRY LinkProgram(GLuint a){log("LinkProgram %u",a);}
void APIENTRY ShaderSource(GLuint a,GLsizei n,const GLchar*const*p,const GLint*len){assert(n==1&&!len);log("ShaderSource %u %s",a,p[0]);}
void APIENTRY TexImage2D(GLenum a,GLint b,GLint c,GLsizei d,GLsizei e,GLint f,GLenum g,GLenum h,const void *p){
    log("TexImage2D %u %d %d %d %d %d %u %u %d",a,b,c,d,e,f,g,h,p!=nullptr);}
void APIENTRY TexParameteri(GLenum a,GLenum b,GLint c){log("TexParameteri %u %u %d",a,b,c);}
void APIENTRY Uniform1i(GLint a,GLint b){log("Uniform1i %d %d",a,b);}
void APIENTRY VertexAttribPointer(GLuint a,GLint b,GLenum c,GLboolean d,GLsizei e,const void*f){log("VertexAttribPointer %u %d %u %u %d %zu",a,b,c,d,e,(size_t)f);}
void* SDL_GL_GetProcAddress(const char*name){
    log("lookup %s",name);
    bool optional=strstr(name,"VertexArray") && (!strcmp(name,"glBindVertexArray")||!strcmp(name,"glBindVertexArrayOES")||
        !strcmp(name,"glDeleteVertexArrays")||!strcmp(name,"glDeleteVertexArraysOES")||
        !strcmp(name,"glGenVertexArrays")||!strcmp(name,"glGenVertexArraysOES"));
    if(!optional && ++mandatory==missing) return nullptr;
    if(optional && optionalMissing && (strstr(name,"DeleteVertexArrays")))return nullptr;
#define FN(x) if(!strcmp(name,"gl" #x))return reinterpret_cast<void*>(&x)
    FN(BindBuffer);FN(BindTexture);FN(UseProgram);FN(AttachShader);FN(BindAttribLocation);FN(BufferData);
    FN(CompileShader);FN(CreateProgram);FN(CreateShader);FN(DeleteBuffers);FN(DeleteTextures);FN(DeleteProgram);FN(DeleteShader);
    FN(EnableVertexAttribArray);FN(GenBuffers);FN(GenTextures);FN(GetString);FN(GetIntegerv);FN(GetShaderiv);FN(GetProgramiv);
    FN(GetShaderInfoLog);FN(GetProgramInfoLog);FN(GetUniformLocation);FN(LinkProgram);FN(ShaderSource);
    FN(TexImage2D);FN(TexParameteri);FN(Uniform1i);FN(VertexAttribPointer);FN(BindVertexArray);FN(DeleteVertexArrays);FN(GenVertexArrays);
#undef FN
    if(!strcmp(name,"glBindVertexArrayOES"))return reinterpret_cast<void*>(&BindVertexArray);
    if(!strcmp(name,"glDeleteVertexArraysOES"))return reinterpret_cast<void*>(&DeleteVertexArrays);
    if(!strcmp(name,"glGenVertexArraysOES"))return reinterpret_cast<void*>(&GenVertexArrays);
    return reinterpret_cast<void*>(&Dummy);
}
void setup(int id,int kind,int fail=0,int shader=0,int link=0,int noVao=0,int zeroVao=0){
    context=id;mandatory=compileCount=0;missing=fail;shaderFailure=shader;linkFail=link;optionalMissing=noVao;vaoZero=zeroVao;
    version=kind==0?"OpenGL ES 2.0":kind==1?"OpenGL ES 3.2":kind==2?"OpenGL ES 2.0":nullptr;
    extensions=kind==2?"GL_OES_vertex_array_object":"";
    nextId=1000*id;currentProgram=17+id;currentBuffer=27+id;currentTexture=37+id;currentArray=47+id;
    log("context %d kind %d fail %d shader %d link %d optional %d zero %d",id,kind,fail,shader,link,noVao,zeroVao);
}
int main(int argc,char**argv){
 assert(argc==2);trace=fopen(argv[1],"wb");assert(trace);
 for(int kind=0;kind<4;++kind) for(int fail=0;fail<=44;++fail){
    setup(1,kind,fail);bool ok=A_init({320,200});log("result %d mandatory %d",ok,mandatory);
    if(!fail)assert(ok);else assert(!ok);
    A_snapshot(trace);A_destroy();
 }
 for(int kind=0;kind<3;++kind)for(int failure=0;failure<5;++failure){
    setup(1,kind,0,failure==1?1:failure==2?2:0,failure==3,failure==4,0);
    bool ok=A_init({640,480});log("result %d",ok);A_snapshot(trace);A_destroy();
 }
 setup(1,1,0,0,0,0,1);assert(A_init({320,240}));A_snapshot(trace);A_destroy();
 // A and B keep distinct dispatch/resource state, including existing
 // optional VAO members surviving a later GLES2 init.
 setup(1,1);assert(A_init({320,200}));A_snapshot(trace);
 setup(2,2);assert(B_init({640,480}));B_snapshot(trace);A_snapshot(trace);
 setup(1,0);A_forget();A_snapshot(trace);assert(A_init({480,320}));A_snapshot(trace);B_snapshot(trace);
 A_destroy();setup(2,2);B_destroy();A_snapshot(trace);B_snapshot(trace);
 fclose(trace);
}
''')
    includes=['/I'+t,'/I'+str(root/'source/build/include'),'/I'+str(root/'source/glad/include')]
    traces=[]
    for kind in ('original','local','candidate'):
        owners=[]
        for owner in ('A','B'):
            f=w/(kind+owner+'.cpp')
            f.write_text(owner_template.replace('@OWNER@',owner).replace('@BODY@','original' if kind=='original' else 'candidate')
                .replace('@SHARED@','#define EDUKE_SHARED_PALETTE_SURFACE_INIT 1' if kind=='candidate' else ''))
            owners.append(f)
        exe=w/(kind+'.exe');trace=w/(kind+'.trace')
        extra=[root/'android/app/jni/core_palette_surface_init.cpp'] if kind=='candidate' else []
        subprocess.run([compiler,'/nologo','/std:c++17','/EHsc','/O2',*includes,*owners,driver,*extra,'/Fe:'+str(exe)],cwd=w,check=True)
        subprocess.run([exe,trace],cwd=w,check=True,timeout=20)
        traces.append(trace.read_bytes())
    assert traces[0]==traces[1]==traces[2], 'Classic palette ordered GL trace or owner resources differ'
    print(f'PASS 180 mandatory lookup cases, shader/link/VAO failures, A/B/A loss and resources: {len(traces[0])} bytes SHA256 {hashlib.sha256(traces[0]).hexdigest()}')
