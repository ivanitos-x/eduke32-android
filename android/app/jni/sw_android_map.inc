#include "android_map_gestures.inc"

static int androidMapAngle;

void SW_AndroidResetMapView(int angle)
{
    androidMapAngle = angle & 2047;
    AndroidResetMapGestures();
}

void SW_AndroidMapView(int *x, int *y, int *angle)
{
    extern SWBOOL ScrollMode2D;
    extern int Follow_posx, Follow_posy;
    bool const enabled = touchMode.load() == TOUCH_SCREEN_AUTOMAP;
    if (!ScrollMode2D)
        androidMapAngle = *angle & 2047;
    if (enabled)
        zoom = AndroidConsumeMapZoom(zoom, 48, 4096);
    else
        AndroidResetMapGestures();
    int32_t mx = ScrollMode2D ? Follow_posx : *x;
    int32_t my = ScrollMode2D ? Follow_posy : *y;
    if (AndroidConsumeMapNavigation(&mx, &my, &androidMapAngle, zoom, enabled))
    {
        ScrollMode2D = TRUE;
        Follow_posx = mx;
        Follow_posy = my;
    }
    if (ScrollMode2D)
    {
        *x = Follow_posx;
        *y = Follow_posy;
        *angle = androidMapAngle;
    }
}

