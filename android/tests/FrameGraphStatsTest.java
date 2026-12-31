package com.codex.eduke32;

final class FrameGraphStatsTest {
    static void check(boolean value) { if (!value) throw new AssertionError(); }
    static void sample(int[] a,int i,int ms,int cpu,int swap) {
        int p=FrameGraphStats.HEADER+i*FrameGraphStats.STRIDE;
        a[p]=ms;a[p+1]=cpu;a[p+2]=swap;
    }
    public static void main(String[] args) {
        FrameGraphStats stats=new FrameGraphStats();
        int[] a=new int[FrameGraphStats.BUFFER_SIZE];
        a[1]=90;
        for(int i=0;i<90;i++)sample(a,i,11111,4000,2000);
        check(stats.update(a,90) && Math.abs(stats.fps-90.0)<0.01 && stats.latest==11111 && stats.maximum==11111);
        sample(a,30,134000,15000,5000);
        sample(a,60,464000,20000,100000);
        sample(a,89,148000,-1,10000);
        check(stats.update(a,90) && stats.maximum==464000 && stats.latest==148000 && stats.cpu==-1 && stats.swap==10000);
        check(Math.abs(stats.fps-90_000_000.0/(87*11111+134000+464000+148000))<0.001);
        check(stats.scale==464000 && stats.count==90);
        sample(a,89,148000,-1,150000);check(!stats.update(a,90)&&stats.count==0);
        a[1]=1;sample(a,0,Integer.MAX_VALUE,Integer.MAX_VALUE,0);
        check(stats.update(a,1)&&stats.maximum==Integer.MAX_VALUE&&Double.isFinite(stats.fps));
        sample(a,0,0,-1,0);check(!stats.update(a,1));
        check(!stats.update(a,0)&&stats.cpu==-1);
        System.out.println("PASS Java real-history graph stats: 90 Hz, stalls, FPS/latest/max, CPU unavailable and invalid bounds");
    }
}
