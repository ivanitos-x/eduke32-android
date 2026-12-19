package com.codex.eduke32;

import android.content.Context;
import android.view.View;
import android.view.ViewGroup;

/** Compact argument chips wrap at the actual available width, including split screen. */
final class ArgumentChipGroup extends ViewGroup {
    private final int gap;
    ArgumentChipGroup(Context context) {
        super(context);
        gap=Math.round(6*getResources().getDisplayMetrics().density);
    }

    @Override protected void onMeasure(int widthSpec,int heightSpec) {
        int width=MeasureSpec.getSize(widthSpec);
        for(int i=0;i<getChildCount();i++){
            getChildAt(i).measure(MeasureSpec.makeMeasureSpec(width,MeasureSpec.AT_MOST),
                    MeasureSpec.makeMeasureSpec(0,MeasureSpec.UNSPECIFIED));
        }
        setMeasuredDimension(width,resolveSize(arrange(width,false,Integer.MAX_VALUE),heightSpec));
    }
    @Override protected void onLayout(boolean changed,int left,int top,int right,int bottom){
        arrange(right-left,true,bottom-top);
    }
    private int arrange(int width,boolean layout,int height){
        int x=0,y=0,row=0;
        for(int i=0;i<getChildCount();i++){
            View chip=getChildAt(i);
            int w=chip.getMeasuredWidth(),h=chip.getMeasuredHeight();
            if(x>0 && x+w>width){
                x=0;
                y+=row+gap;
                row=0;
            }
            if(layout){
                boolean fits=y+h<=height;
                chip.setImportantForAccessibility(fits?IMPORTANT_FOR_ACCESSIBILITY_AUTO:IMPORTANT_FOR_ACCESSIBILITY_NO);
                if(fits)chip.layout(x,y,x+w,y+h);
                else chip.layout(0,0,0,0);
            }
            row=Math.max(row,h);
            x+=w+gap;
        }
        return y+row;
    }
}
