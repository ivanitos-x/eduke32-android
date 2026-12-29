"""Compare canonical bytes and actual scan lookup/config/showkeys snippets."""
import hashlib,importlib.util,re,subprocess,sys,tempfile
from pathlib import Path
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[2]
legacy=Path(sys.argv[1]); nb=Path(sys.argv[2])
spec=importlib.util.spec_from_file_location('overlay',root/'android/rebuild-saf-release-adapters.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
old=(nb/'mact/include/keyboard.h').read_text()
table=(root/'source/mact/include/scancode_table.inc').read_text()
pattern=r'\{\s*"([^"]+)",\s*(0x[0-9a-f]+)\s*\}'
assert re.findall(pattern,old)==re.findall(pattern,table) and len(re.findall(pattern,table))==102
def lookup_func(source):
 match=re.search(r'        int match = 0;\s*for \(;.*?\n        }',source,re.S)
 assert match
 body=match[0]
 assert 'match < ARRAY_SSIZE(sctokeylut)' in body
 expression=re.search(r'CONTROL_BindKey\(keys\[k\], tempbuf, 1, (.*)\);',source)[1]
 return 'const char *config_NAME(int code) { int keys[]={code}; int k=0; '+body+'\n return '+expression+'; }\n'
sources={
 'duke':(root/'source/duke3d/src/config.cpp').read_text(),
 'blood':(nb/'blood/src/config.cpp').read_text().replace('for (; sctokeylut[match].key; match++)','for (; match < ARRAY_SSIZE(sctokeylut); ++match)').replace('sctokeylut[match].key ? sctokeylut[match].key : "<?>"','match < ARRAY_SSIZE(sctokeylut) ? sctokeylut[match].key : "<?>"'),
 'redneck':m.legacy_keyboard_source(legacy,'redneck',legacy/'rr/src/config.cpp'),
 'exhumed':m.legacy_keyboard_source(legacy,'exhumed',legacy/'exhumed/src/config.cpp'),
}
# Assert all four actual skip-sentinel and bind/free branches remain present.
for s in sources.values():
 assert 'if (keys[k] == 0xff || !keys[k])' in s and 'CONTROL_FreeKeyBind(keys[k]);' in s
rr=m.legacy_keyboard_source(legacy,'redneck',legacy/'rr/src/osdcmds.cpp')
show=re.search(r'        for \(int i=0; i < ARRAY_SSIZE\(sctokeylut\); i\+\+\)\s*OSD_Printf\("%s\\n",sctokeylut\[i\]\.key\);\s*for \(auto ConsoleButton : ConsoleButtons\)\s*OSD_Printf\("%s\\n",ConsoleButton\);',rr)[0]
buttons=re.search(r'const char \*const ConsoleButtons\[\] =\s*\{.*?\};',rr,re.S)[0]
lookup=(root/'source/mact/src/keyboard.cpp').read_text().split('// this is horrible!')[1]
host=r"""
#include <cstdint>
#include <cstring>
#include <cassert>
#include <string>
#include <vector>
#include <cctype>
#include "android_scancode_table.h"
typedef uint8_t kb_scancode;
#define sctokeylut AndroidScanCodeTable
#define Bstrcasecmp _stricmp
#define ARRAY_SSIZE(x) int(sizeof(x)/sizeof(*x))
static const AndroidScanCodeEntry oracle[] = {
"""+old.split('sctokeylut[] = {\n')[1].split('\n};')[0]+r"""
};
std::vector<std::string> listing;
void OSD_Printf(const char *format,const char* key){assert(!strcmp(format,"%s\n"));listing.push_back(key);}
"""+buttons+lookup+"\n"+''.join(lookup_func(s).replace('config_NAME','config_'+name) for name,s in sources.items())+r"""
void showkeys(){"""+show+r"""}
int main(){
 assert(sizeof(sctokeylut)/sizeof(*sctokeylut)==102);
 for(int i=0;i<102;i++){assert(sctokeylut[i].sc==oracle[i].sc);assert(!strcmp(sctokeylut[i].key,oracle[i].key));}
 for(int code=0;code<256;code++){
   const char* expected="";
   for(const auto& e:oracle)if(e.sc==code){expected=e.key;break;}
   assert(!strcmp(KB_ScanCodeToString(code),expected));
   for(auto fn:{config_duke,config_blood,config_redneck,config_exhumed})
     assert(!strcmp(fn(code),*expected?expected:"<?>"));
 }
 for(const auto& e:oracle){
   assert(KB_StringToScanCode(e.key)==e.sc);
   std::string mixed=e.key;for(auto& ch:mixed)ch=char(std::tolower((unsigned char)ch));
   assert(KB_StringToScanCode(mixed.c_str())==e.sc);
 }
 for(const char* bad:{"","not a key","Kpad99","escape ","Unknown","0x59"}) assert(KB_StringToScanCode(bad)==0);
 showkeys();assert(listing.size()==102+sizeof(ConsoleButtons)/sizeof(*ConsoleButtons));
 for(int i=0;i<102;i++)assert(listing[i]==oracle[i].key);
 for(int i=0;i<sizeof(ConsoleButtons)/sizeof(*ConsoleButtons);i++)assert(listing[102+i]==ConsoleButtons[i]);
}
"""
with tempfile.TemporaryDirectory() as d:
 t=Path(d);src=t/'scan.cpp';src.write_text(host)
 vc=Path(r'D:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat')
 cmd=f'call "{vc}" >nul && cl /nologo /EHsc /J /O2 /I"{root/"source/mact/include"}" "{src}" "{root/"android/app/jni/core_scancode_table.cpp"}" /Fe:"{t/"scan.exe"}" && "{t/"scan.exe"}"'
 batch=t/'run.cmd';batch.write_text('@echo off\n'+cmd+'\n');subprocess.run(['cmd','/c',str(batch)],cwd=t,check=True)
print('PASS 256 scan codes x 5 paths, 204 exact/case-insensitive names, six invalid names, RR ordered 102 keys + 10 mouse labels, unchanged bind/free gates.')
