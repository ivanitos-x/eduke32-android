package com.codex.eduke32;

import java.io.*;
import java.nio.*;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;

public class EditorResourcesTest {
    static final GamePreset DUKE=GamePreset.DUKE3D;
    static File root;
    static void check(boolean result){ if(!result)throw new AssertionError(); }
    static byte[] ascii(String text){return text.getBytes(java.nio.charset.StandardCharsets.US_ASCII);}
    // Header probes only. No engine assets or playable recordings.
    static byte[] header(int version){
        byte[] h=new byte[680];h[0]=1;h[4]=(byte)version;h[7]=2;h[10]=1;return h;
    }
    static void file(String name,byte[] bytes)throws Exception{Files.write(root.toPath().resolve(name),bytes);}
    static ArgumentHints hints(String text,GamePreset game){return new ArgumentHints(text,text.length(),root,game,true);}
    static String complete(String text,int pos,String item){
        ArgumentHints h=new ArgumentHints(text,pos,root,DUKE,true);
        check(h.items.contains(item));
        return text.substring(0,h.start)+h.insert(item)+text.substring(h.end);
    }
    static BatchLaunch read(String line,GamePreset game)throws Exception{
        return BatchLaunch.read("eduke32 "+line,root,game);
    }
    public static void main(String[] args)throws Exception{
        root=Files.createTempDirectory(Paths.get(args[0]),"editor").toFile();
        for(String name:new String[]{"shhe.GRP","eduke32.log","eduke32.cfg","textures.cache","bad.dmo","bad.edm"})
            file(name,ascii("unrelated data"));
        check(hints("eduke32 -d ",DUKE).help.contains("No compatible demos"));
        check(hints("eduke32 -d",DUKE).items.isEmpty());
        file("Map one.map",new byte[]{1});
        String middle="eduke32 -map -debug";
        check(complete(middle,12,"Map one.map").equals("eduke32 -map \"Map one.map\" -debug"));
        check(complete("eduke32 -map",12,"Map one.map").equals("eduke32 -map \"Map one.map\" "));
        check(complete("eduke32 -",9,"-map").equals("eduke32 -map "));
        check(complete("eduke32   -",11,"-d").equals("eduke32   -d "));
        check(hints("eduke32 -",DUKE).label("-d").contains("Play demo"));
        for(GamePreset game:GamePreset.values()){
            String prefix="eduke32 -";
            ArgumentHints debug=new ArgumentHints(prefix,prefix.length(),root,game,true);
            ArgumentHints release=new ArgumentHints(prefix,prefix.length(),root,game,false);
            check(debug.items.contains("-debug"));
            check(!release.items.contains("-debug"));
            List<String> normal=new ArrayList<>(debug.items);
            normal.remove("-debug");
            check(normal.equals(release.items));
            String saved="eduke32 -debug";
            ArgumentHints old=new ArgumentHints(saved,saved.length(),root,game,false);
            check(old.warning && !old.error && old.help.contains("-debug unavailable"));
            check(BatchLaunch.read(saved,root,game).debug);
        }
        byte[] d=header(117);
        ByteBuffer group=ByteBuffer.allocate(32+d.length).order(ByteOrder.LITTLE_ENDIAN);
        group.put(ascii("KenSilverman")).putInt(1).put(ascii("ARCH.DMO")).position(28);
        group.putInt(d.length).put(d);file("DUKE3D.GRP",group.array());
        byte[] rr=header(108);
        rr[546]=49; // compressed input in the POCO's stock DEMO1.DMO
        file("First run.dmo",d);file("other.dmo",rr);
        check(read("-d OTHER.DMO",GamePreset.REDNECK).args.equals(Arrays.asList("-dother.dmo")));
        ArgumentHints demos=hints("eduke32 -d ",DUKE);
        check(demos.items.equals(Arrays.asList("ARCH.DMO","First run.dmo")));
        check(demos.label("ARCH.DMO").contains("DUKE3D.GRP"));
        check(demos.label("First run.dmo").contains("Loose file"));
        check(read("-d arch.dmo",DUKE).args.equals(Arrays.asList("-dARCH.DMO")));
        for(String command:new String[]{"-d missing.dmo","-d bad.dmo","-d"}){
            try{read(command,DUKE);throw new AssertionError(command);}
            catch(IOException expected){check(expected.getMessage().contains("emo"));}
        }
        check(hints("eduke32 -d ",GamePreset.BLOODCM).items.isEmpty());
        check(hints("eduke32 -d ",GamePreset.REDNECK).items.equals(Arrays.asList("other.dmo")));
        byte[] dem=new byte[64];ByteBuffer.wrap(dem).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(0x1a4d4544).putShort((short)0x115).putInt(0).putInt(1).putInt(1);
        file("BLOOD.DEM",dem);
        check(read("-d BLOOD.DEM",GamePreset.NBLOOD).args.equals(Arrays.asList("-playback","BLOOD.DEM")));
        ByteBuffer rff=ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN);
        rff.put(ascii("RFF\032")).putShort((short)0x301).putShort((short)0).putInt(80).putInt(1);
        rff.put(dem);
        rff.position(96);rff.putInt(16).putInt(dem.length);
        rff.position(112);rff.put((byte)16).put(ascii("DEMPACKED"));
        for(int j=0;j<64;j++)rff.array()[16+j]^=(byte)(j>>1);
        for(int j=0;j<48;j++)rff.array()[80+j]^=(byte)((160+j)>>1);
        file("BLOOD.RFF",rff.array());
        check(hints("eduke32 -d pa",GamePreset.NBLOOD).archived.contains("PACKED.DEM"));
        check(read("-d packed.dem",GamePreset.NBLOOD).args.equals(Arrays.asList("-playback","PACKED.DEM")));
        byte[] vcr=new byte[160];vcr[0]=1;file("demo.vcr",vcr);
        ByteBuffer stuff=ByteBuffer.allocate(32+vcr.length).order(ByteOrder.LITTLE_ENDIAN);
        stuff.put(ascii("KenSilverman")).putInt(1).put(ascii("ARCH.VCR"));
        stuff.position(28);stuff.putInt(vcr.length).put(vcr);
        file("STUFF.DAT",stuff.array());
        check(hints("eduke32 -d ar",GamePreset.EXHUMED).archived.contains("ARCH.VCR"));
        check(read("-d arch.vcr",GamePreset.EXHUMED).args.equals(Arrays.asList("-playback","ARCH.VCR")));
        check(read("-d demo.vcr",GamePreset.EXHUMED).args.equals(Arrays.asList("-playback","demo.vcr")));
        file("my bank.sf2",ascii("RIFF....sfbk"));
        file("music one.mid",ascii("MThd........"));
        file("invalid.mid",ascii("invalid file"));
        Files.createDirectory(root.toPath().resolve("music"));
        file("music/song.mp3",ascii("ID3........."));
        try(ZipOutputStream z=new ZipOutputStream(new FileOutputStream(new File(root,"extra.grp")))){
            z.putNextEntry(new ZipEntry("theme.mid"));z.write(ascii("MThd........"));z.closeEntry();
            z.putNextEntry(new ZipEntry("packed.dmo"));z.write(d);z.closeEntry();
        }
        check(hints("eduke32 -g extra.grp -music ",DUKE).items.equals(Arrays.asList("music one.mid","music/song.mp3","theme.mid")));
        check(hints("eduke32 -g extra.grp -d ",DUKE).label("packed.dmo").contains("extra.grp"));
        check(hints("eduke32 -midibank ",DUKE).items.equals(Arrays.asList("my bank.sf2")));
        file("wrong.sf2",ascii("OggS........."));
        for(GamePreset game:GamePreset.values()){
            boolean bank=game!=GamePreset.SHADOWWARRIOR && game!=GamePreset.EXHUMED;
            ArgumentHints flags=hints("eduke32 -m",game);
            check(flags.items.contains("-music") && flags.items.contains("-midibank")==bank);
            List<String> empty=Collections.emptyList();
            check(MapCatalog.load(root,game,empty,"-midibank",false).names.containsKey("my bank.sf2")==bank);
            MapCatalog tree=MapCatalog.loadTree(ResourceTree.local(root),game,empty,"-midibank",true);
            check(tree.names.containsKey("my bank.sf2")==bank && !tree.names.containsKey("wrong.sf2"));
            if(bank)continue;
            try{read("-midibank \"my bank.sf2\"",game);throw new AssertionError();}
            catch(IOException expected){
                check(expected.getMessage().equals(game==GamePreset.SHADOWWARRIOR
                        ? "VoidSW supports FLAC and OGG tracks" : "Exhumed uses CD audio, not a MIDI bank"));
            }
        }
        String audio="-midibank \"my bank.sf2\" -music \"music one.mid\"";
        check(BatchLaunch.sessionAudio("eduke32 "+audio));
        BatchLaunch.Routing routed=new BatchLaunch.Routing(read(audio+" -map \"Map one.map\"",DUKE).args.toArray(new String[0]));
        check("my bank.sf2".equals(routed.bank) && "music one.mid".equals(routed.track));
        check(Arrays.equals(routed.nativeArgs,new String[]{"-map","Map one.map"}));
        BatchLaunch mp3=read("-midibank \"my bank.sf2\" -music music/song.mp3",DUKE);
        check(mp3.args.equals(Arrays.asList("-music","music/song.mp3")) && !mp3.warnings.isEmpty());
        check(read("-music music/song.mp3",GamePreset.NBLOOD).args.isEmpty());
        check(BatchLaunch.read("eduke32 -music music/song.mp3",root,DUKE,false).args.isEmpty());
        check(read("-music music/song.mp3",GamePreset.EXHUMED).args.size()==2);
        check(read("-music -debug",DUKE).args.isEmpty());
        check(read("-midibank absent.sf2",DUKE).args.isEmpty());
        byte[] ogg=new byte[32];
        System.arraycopy(new byte[]{'O','g','g','S'},0,ogg,0,4);
        file("Music.OGG",ogg);
        check(read("-midibank \"my bank.sf2\" -music music.ogg",GamePreset.REDNECK)
                .args.equals(Arrays.asList("-music","Music.OGG")));
        check(read("-forcegl",DUKE).args.isEmpty());
        for(String bad:new String[]{"-music ../theme.mid","-music other.dmo","-midibank eduke32.cfg"}){
            try{read(bad,DUKE);throw new AssertionError();}catch(IOException expected){}
        }
        if(args.length>1 && new File(args[1],"BloodCM.grp").isFile()){
            root=new File(args[1]);
            for(String flag:new String[]{"-map","-d","-music"}){
                MapCatalog c=MapCatalog.load(root,GamePreset.BLOODCM,Collections.emptyList(),flag,false);
                int n=0;
                for(String name:c.names.values())if("BloodCM.grp".equals(c.sources.get(name))){
                    check(!read(flag+" \""+name+"\"",GamePreset.BLOODCM).args.isEmpty());n++;
                }
                System.out.println(flag+" resolved archive entries "+n);
            }
        }
    }
}
