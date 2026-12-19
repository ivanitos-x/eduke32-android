package com.codex.eduke32;

/** Shell-only single demo for the currently selected preset. */
public final class DebugDemoActivity extends LauncherActivity {
    private boolean consumed;
    @Override protected void onResume(){
        super.onResume();
        if(consumed)return;
        consumed=true;
        String bat=getIntent().getStringExtra("bat");
        getIntent().removeExtra("bat");
        if(bat==null || bat.length()>256 ||
                !bat.matches("(?i)eduke32 +-d +[a-z0-9_][a-z0-9_.-]*[.](dmo|edm|dem|vcr)")){
            android.widget.Toast.makeText(this,"Expected one eduke32 -d filename command",1).show();
            finish();
            return;
        }
        runDemo(bat);
    }
}
