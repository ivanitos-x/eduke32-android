"""Run with Python + JDK 17. Exercise the real launcher SAF branches against fake Android storage and UI."""
import os, pathlib, subprocess, tempfile

root = pathlib.Path(__file__).resolve().parents[2]
folder = root / 'android/app/src/main/java/com/codex/eduke32'
source = (folder / 'LauncherActivity.java').read_text(encoding='utf-8')


def section(start, end):
    a = source.index(start)
    return source[a:source.index(end, a)]


def method(start):
    return section(start, '\n    }') + '\n    }\n'


# Inline only the SAF branches. No Android device, files, grants or real preferences.
code = r'''
package com.codex.eduke32;
import java.util.*;
import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
public class SelectionTest {
    interface Click {void onClick(Dialog dialog,int which);}
    static class Dialog { boolean showing=true; void dismiss(){showing=false;} }
    Click confirm;
    class Builder {
        Builder setTitle(String t){return this;}
        Builder setMessage(String t){return this;}
        Builder setNegativeButton(String t, Click c){return this;}
        Builder setPositiveButton(String t, Click c){confirm=c;return this;}
        void show(){}
    }
    Builder batchDialog(){return new Builder();}
    static class Toast {
        static final int LENGTH_LONG=1;
        static Toast makeText(Object c,String s,int t){return new Toast();}
        void show(){}
    }
    static class Uri {
        String id;
        static Uri parse(String s){Uri u=new Uri();u.id=s;return u;}
        public String toString(){return id;}
        String getAuthority(){return "com.android.externalstorage.documents";}
    }
    static class DocumentsContract {
        static final String EXTRA_INITIAL_URI="initial";
        static Uri buildDocumentUri(String a,String id){return Uri.parse(id);}
        static String getTreeDocumentId(Uri u){return u.id.substring(u.id.indexOf("/tree/")+6);}
    }
    static class Intent {
        static final int FLAG_GRANT_READ_URI_PERMISSION=1,FLAG_GRANT_WRITE_URI_PERMISSION=2,
            FLAG_GRANT_PERSISTABLE_URI_PERMISSION=64,ACTION_OPEN_DOCUMENT_TREE=42;
        Uri result,initial;
        Intent(int action){}
        Intent(String tree){result=Uri.parse(tree);}
        void addFlags(int f){}
        void putExtra(String k,Uri u){initial=u;}
        int getFlags(){return 67;}
        Uri getData(){return result;}
    }
    static final int MODE_PRIVATE=0,RESULT_OK=-1;
    static class Prefs extends LinkedHashMap<String,String>{
        Prefs(){}
        Prefs(String json){}
        boolean has(String id){return entries.containsKey(id);}
        void put(String id,Prefs p){entries.put(id,p);}
        String getString(String k,String d){return getOrDefault(k,d);}
        Prefs edit(){return this;}
        Prefs putString(String k,String v){put(k,v);return this;}
        Prefs remove(String k){super.remove(k);return this;}
        void apply(){}
        String optString(String k){return getString(k,"");}
        String getString(String k){return get(k);}
        void putInt(String k,int v){put(k,""+v);}
        int getInt(String k){return Integer.parseInt(get(k));}
        Prefs optJSONObject(String k){return entries.get(k);}
        Prefs getJSONObject(String k){return Objects.requireNonNull(entries.get(k));}
    }
    static class Bundle extends Prefs {
        Bundle child;
        void putBundle(String k,Bundle b){child=b;}
        Bundle getBundle(String k){return child;}
    }
    enum GamePreset { DUKE3D;
        String id="duke3d";
        static GamePreset fromId(String id){return DUKE3D;}
    }
    static class SafReadTree {
        SafReadTree(Object o,Uri u){}
        SafReadTree resourceTree(){return this;}
        static boolean missing;
        void readText(String name,int limit) throws IOException { if(missing)throw new IOException(); }
        static boolean covers(Uri u,Uri v){
            return ScopedBackupPolicy.covers(u.getAuthority(),DocumentsContract.getTreeDocumentId(u),DocumentsContract.getTreeDocumentId(v));
        }
        static Uri grantFor(Object c,Uri v){
            for (String g:grants) if(covers(Uri.parse(g),v))return Uri.parse(g);
            return null;
        }
    }
    Map<String,String> sessionEdits = new HashMap<>();
    String runningAudioKey;
    void syncPresetBackup(){}
    static final Map<String,Prefs> entries=new LinkedHashMap<>();
    static final Set<String> grants=new HashSet<>();
    static final Prefs settings=new Prefs();
    GamePreset preset=GamePreset.DUKE3D,pendingDirectPreset;
    boolean available(GamePreset g){return true;}
    Prefs getSharedPreferences(String k,int m){return settings;}
    Prefs getPreferences(int m){return new Prefs();}
    Prefs customPresets(){return new Prefs(){ public String toString(){return entries.toString();} };}
    void saveCustomPresets(Prefs p){settings.put("custom_presets",entries.toString());}
    SelectionTest getContentResolver(){return this;}
    void takePersistableUriPermission(Uri u,int flags){assert flags==3; grants.add(u.id);}
    Intent picker;
    String label;
    int errors;
    void launchError(String s){errors++;}
    void startActivityForResult(Intent i,int code){picker=i;}
    void showLauncher(){label=safFolderLabel("saf_tree");}
    static String tree(String name){return "content://com.android.externalstorage.documents/tree/primary:Mods/"+name;}
'''
if 'private void saveNamedPreset(' in source:
    code += method('    private void saveNamedPreset(')
    code += method('    private boolean editingSafFolder(') + method('    private String argumentKey(')
    code += method('    private void selectSavedBatch(')
code += section('    private static final int PICK_SAF_FOLDER', '    private SafReadTree safTree(')
code += section('    private String activeCustomPreset(', '        File folder = DirectGameStorage.selected(this, preset);') + '        return "";\n    }\n'
code += section('    private boolean selectCustomPreset(', '            File folder = new File(entry.getString("folder"));') + '''
        } catch(Exception e){launchError(e.getMessage());} return false;
    }
    Dialog click(String id){
        Prefs entry=entries.get(id);
        Dialog dialog=new Dialog();
        Runnable tap=''' + section('() -> { if (selectCustomPreset' if '() -> { if (selectCustomPreset' in source else '() -> {\n                        if (selectCustomPreset', ',\n                    selected ?') + ''';
        tap.run();return dialog;
    }
    void onActivityResult(int requestCode,int resultCode,Intent data){
        if(true){
''' + section('            if (requestCode==PICK_SAF_CUSTOM' if 'if (requestCode==PICK_SAF_CUSTOM' in source else '            if(requestCode==PICK_SAF_CUSTOM', '        if(requestCode==DirectGameStorage.ACCESS)') + '''
    }
'''
code += method('    private void chooseGameFolder()').split('        pendingDirectPreset = preset;')[0] + '    }\n'
code = code.replace('org.libsdl.app.BuildConfig.SAF_EXPERIMENT','true').replace('if(true){\n            if(savedId', 'if(settings!=null){\n            if(savedId')
code = code.replace('android.content.SharedPreferences.Editor','Prefs').replace('org.json.JSONException','IllegalStateException').replace('android.content.SharedPreferences','Prefs').replace('org.json.JSONObject','Prefs').replace('android.app.Dialog','Dialog').replace('android.os.Build.VERSION.SDK_INT','34').replace('android.provider.DocumentsContract','DocumentsContract')
if 'pendingSafPick' in source:
    code += '    void save(Bundle state){' + section('if (pendingSafPick != null) state.putBundle', '\n') + '}\n'
    code += '    void restore(Bundle state){' + section('pendingSafPick=state.getBundle', '}') + '}\n'
else:
    code += '    void save(Bundle b){} void restore(Bundle b){}\n'
code += r'''
    public static void main(String[] args) throws Exception {
        for(String id:new String[]{"Imperium","SSTTC","DNF"}){
            Prefs p=new Prefs();
            p.put("name",id);p.put("game","duke3d");p.put("saf_uri",tree(id));p.put("batch",id+".bat");
            entries.put(id,p);
        }
        String original=entries.toString();
        grants.add(tree("Imperium"));grants.add(tree("DNF"));
        SelectionTest a=new SelectionTest();
        assert !a.click("Imperium").showing;
        assert a.activeCustomPreset(a.customPresets()).equals("Imperium");
        Dialog old=a.click("SSTTC");
        assert old.showing && a.picker.initial.id.equals("primary:Mods/SSTTC");
        a.onActivityResult(PICK_SAF_CUSTOM,RESULT_OK,new Intent(tree("SSTTC")));
        assert a.label.equals("primary:Mods/SSTTC") && a.activeCustomPreset(a.customPresets()).equals("SSTTC");
        a.chooseGameFolder();
        // Simulate DocumentsUI remembering its last folder if no initial URI is supplied.
        String initial=a.picker.initial==null?"primary:Mods/DNF":a.picker.initial.id;
        System.out.println("priorChooser="+old.showing+" status="+a.label+" picker="+initial);
        if(args.length!=0) {
            assert old.showing && a.picker.initial==null;
            return;
        }
        assert !old.showing && initial.equals(a.label);
        a.onActivityResult(PICK_SAF_FOLDER,0,null);
        a.onActivityResult(PICK_SAF_FOLDER,RESULT_OK,new Intent(tree("DNF")));
        assert a.label.equals("primary:Mods/SSTTC");
        a.click("Imperium");a.chooseGameFolder();
        assert a.picker.initial.id.equals("primary:Mods/Imperium");
        Bundle state=new Bundle();a.save(state);
        SelectionTest b=new SelectionTest();b.restore(state);
        b.onActivityResult(PICK_SAF_FOLDER,RESULT_OK,new Intent(tree("DNF")));
        assert b.label.equals("primary:Mods/DNF") && settings.get("active_custom_preset").isEmpty();
        b.click("Imperium");b.chooseGameFolder();b.click("SSTTC");
        String prior=settings.toString();
        b.onActivityResult(PICK_SAF_FOLDER,RESULT_OK,new Intent(tree("DNF")));
        assert settings.toString().equals(prior) && b.errors==1;
        grants.remove(tree("Imperium"));
        b.click("Imperium");
        b.onActivityResult(PICK_SAF_CUSTOM,RESULT_OK,new Intent(tree("DNF")));
        assert b.errors==2 && settings.toString().equals(prior);
        b.click("Imperium");b.save(state);
        SelectionTest c=new SelectionTest();c.restore(state);
        c.onActivityResult(PICK_SAF_CUSTOM,RESULT_OK,new Intent(tree("Imperium")));
        assert c.label.equals("primary:Mods/Imperium") && settings.get("duke3d_batch").equals("Imperium.bat");
        c.chooseGameFolder();
        String selected=settings.toString();
        c.onActivityResult(PICK_SAF_FOLDER,RESULT_OK,new Intent("content://com.android.externalstorage.documents/tree/primary:Mods"));
        assert settings.toString().equals(selected) && c.label.equals("primary:Mods/Imperium");
        assert entries.toString().equals(original);
        // Reproduce the observed data: three IDs share one URI. The built-in profile is DNF.
        entries.get("Imperium").put("saf_uri",tree("SSTTC"));
        Prefs other=new Prefs();other.putAll(entries.get("SSTTC"));other.put("name","ssttc");entries.put("lower",other);
        settings.put("duke3d_builtin_saf_tree",tree("DNF"));
        c.click("Imperium");
        c.chooseGameFolder();
        assert c.picker.initial.id.equals("primary:Mods/SSTTC");
        c.onActivityResult(PICK_SAF_FOLDER,0,null);
        String saved=entries.toString();
        String twins=other.toString()+entries.get("SSTTC").toString();
        String priorSettings=settings.toString();
        c.pickPresetFolder("Imperium",entries.get("Imperium"));
        c.onActivityResult(PICK_SAF_RELINK,RESULT_OK,new Intent(tree("Imperium")));
        assert c.confirm!=null && saved.equals(entries.toString()) && priorSettings.equals(settings.toString());
        c.confirm=null; // cancel confirmation
        c.pickPresetFolder("Imperium",entries.get("Imperium"));
        c.save(state);
        c=new SelectionTest();c.restore(state);
        c.onActivityResult(PICK_SAF_RELINK,RESULT_OK,new Intent(tree("Imperium")));
        SafReadTree.missing=true;
        c.confirm.onClick(null,0);
        SafReadTree.missing=false;
        assert c.errors==1 && saved.equals(entries.toString()) && priorSettings.equals(settings.toString());
        c.errors=0;
        c.pickPresetFolder("Imperium",entries.get("Imperium"));
        c.onActivityResult(PICK_SAF_RELINK,RESULT_OK,new Intent(tree("Imperium")){int getFlags(){return 0;}});
        c.confirm.onClick(null,0);
        assert c.errors==1 && saved.equals(entries.toString()) && priorSettings.equals(settings.toString());
        c.errors=0;
        c.pickPresetFolder("Imperium",entries.get("Imperium"));
        c.onActivityResult(PICK_SAF_RELINK,RESULT_OK,new Intent(tree("Imperium")));
        c.confirm.onClick(null,0);
        assert c.label.equals("primary:Mods/Imperium");
        assert entries.get("Imperium").get("saf_uri").equals(tree("Imperium"));
        assert settings.get("duke3d_builtin_saf_tree").equals(tree("DNF"));
        assert settings.get("duke3d_batch").equals("Imperium.bat");
        assert twins.equals(other.toString()+entries.get("SSTTC").toString());
        c.pickPresetFolder("lower",other);
        c.onActivityResult(PICK_SAF_RELINK,RESULT_OK,new Intent(tree("DNF")));
        other.put("name","concurrent");
        c.confirm.onClick(null,0);
        assert c.errors==1 && other.get("saf_uri").equals(tree("SSTTC"));
        c.pickPresetFolder("lower",other);
        c.onActivityResult(PICK_SAF_RELINK,RESULT_OK,new Intent(tree("DNF")));
        c.confirm.onClick(null,0);
        assert c.label.equals("primary:Mods/Imperium") && other.get("saf_uri").equals(tree("DNF"));
        c.saveNamedPreset("Imperium","IMPERIUM","duke3d",true,tree("SSTTC"),null,"");
        assert entries.get("Imperium").get("saf_uri").equals(tree("Imperium"));
        String keep=entries.toString();
        c.chooseGameFolder();
        c.onActivityResult(PICK_SAF_FOLDER,RESULT_OK,new Intent(tree("SSTTC")));
        assert keep.equals(entries.toString());
        try {
            c.saveNamedPreset(null,"Stale","duke3d",true,tree("Imperium"),null,"Imperium.bat");
            throw new AssertionError();
        } catch(IllegalStateException expected){}
        assert keep.equals(entries.toString());
        settings.put("duke3d_builtin_batch","DNF.bat");
        settings.put("args:duke3d:","dnf arguments");
        c.selectSavedBatch("new.bat");
        assert settings.get("duke3d_builtin_batch").equals("DNF.bat");
        assert settings.get("args:duke3d:").equals("dnf arguments");
        assert keep.equals(entries.toString());
        c.saveNamedPreset(null,"New","duke3d",true,tree("SSTTC"),null,"new.bat");
        assert settings.get("duke3d_builtin_saf_tree").equals(tree("DNF"));
        assert entries.size()==5 && entries.toString().startsWith(keep.substring(0,keep.length()-1)+", ");
        String newest=new ArrayList<>(entries.keySet()).get(4);
        assert entries.get(newest).get("saf_uri").equals(tree("SSTTC"));
        c.click("Imperium");c.chooseGameFolder();
        assert c.picker.initial.id.equals("primary:Mods/Imperium");
        System.out.println("PASS relink active/inactive, cancel, stale edits, rename, save-as, picker");
    }
}
'''
if 'private void saveNamedPreset(' not in source:
    code=code[:code.index('        // Reproduce the observed data')]+'    }\n}\n'
with tempfile.TemporaryDirectory() as temp:
    f = pathlib.Path(temp) / 'SelectionTest.java'
    f.write_text(code,encoding='utf-8')
    subprocess.run(['javac','-encoding','UTF-8','-d',temp,str(f),str(folder/'ScopedBackupPolicy.java')],check=True)
    subprocess.run(['java','-ea','-cp',temp,'com.codex.eduke32.SelectionTest'] +
                   ([] if 'pendingSafPick' in source else ['before']),check=True)
