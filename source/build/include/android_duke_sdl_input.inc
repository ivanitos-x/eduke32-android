// Duke and Redneck only. Keep text storage local to each adapter.
static char sdl_text[2];

int AndroidKeyEvent(int state, int code,int unicode)
{
    LOGI("AndroidKeyEvent %d %d %d",state,(SDL_Scancode)code,unicode);
    AndroidPushKeyEvent(state, code);
    SDL_EventState(SDL_TEXTINPUT, SDL_ENABLE);

    // if (code == 42)
    //    unicode = 42;

    if (state)
    {
        //if (unicode < 128)
        {
            sdl_text[0] = unicode;
            sdl_text[1] = 0;

            SDL_Event textEvent = {};
            textEvent.type = SDL_TEXTINPUT;
            SDL_strlcpy(textEvent.text.text, sdl_text, sizeof(textEvent.text.text));
            int posted = SDL_PushEvent(&textEvent);
            LOGI("posted = %d",posted);
        }

        if (state == 2)
            AndroidKeyEvent(0, code, unicode);
    }

    return 0;
}

void AndroidMouseMenu(float x,float y)
{
    SDL_Event event = {};
    event.type = SDL_MOUSEMOTION;
    event.motion.x = (int)x;
    event.motion.y = (int)y;
    SDL_PushEvent(&event);
}

void AndroidMouseMenuButton(int state,int button)
{
    SDL_Event event = {};
    event.type = state ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    event.button.which = SDL_TOUCH_MOUSEID;
    event.button.button = button;
    event.button.state = state ? SDL_PRESSED : SDL_RELEASED;
    SDL_PushEvent(&event);
}
