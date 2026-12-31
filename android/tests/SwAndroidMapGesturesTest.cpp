// Link android/app/jni/core_map_gestures.cpp with this fixture.
#include <atomic>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
using std::clamp;
using SWBOOL = int;
constexpr int TRUE = 1, FALSE = 0, TOUCH_SCREEN_AUTOMAP = 6;
std::atomic<int> touchMode{TOUCH_SCREEN_AUTOMAP};
int zoom = 768, xdim = 2400, ydim = 1080;
int16_t sintable[2048];
SWBOOL ScrollMode2D = FALSE;
int Follow_posx = 0, Follow_posy = 0;
#include "../app/jni/sw_android_map.inc"

int main()
{
    constexpr double pi = 3.141592653589793;
    for (int i = 0; i < 2048; ++i)
        sintable[i] = int16_t(lrint(16384 * sin(i * pi / 1024)));
    int count = 0;
    for (int angle : {0,512,1024,1536})
    for (int width : {640,2400})
    for (int height : {480,1080})
    {
        xdim=width; ydim=height; zoom=768; ScrollMode2D=FALSE;
        SW_AndroidResetMapView(angle);
        int x=10000,y=-10000,a=angle;
        SW_AndroidMapView(&x,&y,&a);
        assert(!ScrollMode2D && x==10000 && y==-10000 && a==angle);
        AndroidMapZoom(2.f); AndroidMapRotate(float(pi/2));
        AndroidMapPan(.125f,-.25f);
        SW_AndroidMapView(&x,&y,&a);
        int const expectedAngle=(angle-512)&2047;
        assert(a==expectedAngle && zoom==1536 && ScrollMode2D);
        double co=sintable[-expectedAngle&2047]/16384.0;
        double si=sintable[(1536-expectedAngle)&2047]/16384.0;
        int ex=10000-int(llround((.125*width*co-.25*height*si)*16384/1536));
        int ey=-10000-int(llround((-.25*height*co-.125*width*si)*16384/1536));
        assert(x==ex && y==ey && Follow_posx==x && Follow_posy==y);
        x=-1;y=-2;a=(angle+100)&2047;
        SW_AndroidMapView(&x,&y,&a);
        assert(x==ex && y==ey && a==expectedAngle);
        // Leaving the screen clears gestures without losing the free-scroll view.
        touchMode=1; AndroidMapZoom(.5f); AndroidMapPan(.2f,.2f); AndroidMapRotate(1.f);
        SW_AndroidMapView(&x,&y,&a);
        assert(x==ex && y==ey && a==expectedAngle && zoom==1536);
        touchMode=TOUCH_SCREEN_AUTOMAP;
        SW_AndroidMapView(&x,&y,&a);
        assert(x==ex && y==ey && a==expectedAngle && zoom==1536);
        AndroidMapZoom(2.f); AndroidMapZoom(2.f); AndroidMapZoom(2.f);
        SW_AndroidMapView(&x,&y,&a); assert(zoom==4096);
        for(int i=0;i<10;++i) AndroidMapZoom(.5f);
        SW_AndroidMapView(&x,&y,&a); assert(zoom>=48 && zoom<4096);
        for(int i=0;i<10;++i) AndroidMapZoom(.5f);
        SW_AndroidMapView(&x,&y,&a); assert(zoom==48);
        AndroidMapPan(.2f,.2f); AndroidMapRotate(1.f);
        SW_AndroidResetMapView(angle); Follow_posx=7; Follow_posy=8;
        SW_AndroidMapView(&x,&y,&a); assert(x==7 && y==8 && a==angle);
        ++count;
    }
    printf("SW common map gesture adapter: %d viewport/angle suites passed\n",count);
}
