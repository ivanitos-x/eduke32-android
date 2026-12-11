auto object = (MenuFileSelect_t*)cm->object;
const int32_t MenuFileSelect_scrollbar_rightedge[2] = { 160<<16, 284<<16 };
int32_t i, selected = 0;

Menu_Pre(cm->menuID);

Menu_PreDrawBackground(cm->menuID, origin);

if (object->title != NoTitle)
    Menu_DrawTopBar(origin);


// black translucent background underneath file lists
Menu_BlackRectangle(origin.x + (36<<16), origin.y + (42<<16), 248<<16, 123<<16, 1|32);

// path
Bsnprintf(tempbuf, sizeof(tempbuf), "Path: %s", object->destination);
mgametext(origin.x + object->format[0]->pos.x, origin.y + (32<<16), tempbuf);

uint8_t column_status[2] = { 0, MT_RightSide };

for (i = 0; i < 2; ++i)
{
    if (object->findhigh[i])
    {
        BUILDVFS_FIND_REC *dir;
        int32_t y = 0;
        const int32_t y_upper = object->format[i]->pos.y;
        const int32_t y_lower = klabs(object->format[i]->bottomcutoff);

        int32_t totalHeight = 0;
        for (dir = object->findhigh[i]->usera; dir; dir = dir->next)
        {
            y += object->font[i]->get_yline();
            totalHeight = y;
            y += object->getMarginBottom(i);
        }
        y = 0;

        int32_t ydim_upper, ydim_lower;
        if (y_upper + totalHeight > y_lower)
        {
            ydim_upper = ydim_from_200_16(origin.y + y_upper);
            ydim_lower = ydim_from_200_16(origin.y + y_lower);
        }
        else
        {
            ydim_upper = 0;
            ydim_lower = ydim-1;
        }

        for (dir = object->findhigh[i]->usera; dir; dir = dir->next)
        {
            uint8_t status = column_status[i];
            if (dir == object->findhigh[i] && object->currentList == i)
                status |= MT_Selected;

            Menu_Run_AbbreviateNameIntoBuffer(dir->name, USERMAPENTRYLENGTH);

            const int32_t thisx = object->format[i]->pos.x;
            const int32_t thisy = y - object->scrollPos[i];

            int32_t const height = object->font[i]->get_yline();

            if (0 <= thisy + height && thisy <= klabs(object->format[i]->bottomcutoff) - object->format[i]->pos.y)
            {
                status |= MT_YCenter;

                const int32_t mousex = origin.x + thisx;
                const int32_t mousey = origin.y + y_upper + thisy + ((height>>17)<<16);

#ifdef __ANDROID__
                int32_t const rowWidth = MenuFileSelect_scrollbar_rightedge[i] - thisx - (4 << 16);
                if (object == &M_USERMAP)
                {
                    auto length = Bstrlen(tempbuf);
                    while (length > 3 && Menu_TextSize(mousex, mousey, object->font[i], tempbuf, status).x > rowWidth)
                    {
                        --length;
                        tempbuf[length] = 0;
                        tempbuf[length - 3] = tempbuf[length - 2] = tempbuf[length - 1] = '.';
                    }
                }
#endif
                vec2_t textdim = Menu_Text(mousex, mousey, object->font[i], tempbuf, status, ydim_upper, ydim_lower);
#ifdef __ANDROID__
                if (object == &M_USERMAP)
                    textdim.x = rowWidth;
#endif

                if (MOUSEACTIVECONDITIONAL(cm == m_currentMenu && !Menu_MouseOutsideBounds(&m_mousepos, mousex, mousey, textdim.x, object->font[i]->get_yline())))
                {
                    if (MOUSEWATCHPOINTCONDITIONAL(Menu_MouseOutsideBounds(&m_prevmousepos, mousex, mousey, textdim.x, object->font[i]->get_yline())))
                    {
                        object->findhigh[i] = dir;
                        object->currentList = i;

                        Menu_RunInput_FileSelect_MovementVerify(object);
                    }

                    if (!m_mousecaught && g_mouseClickState == MOUSE_RELEASED && !Menu_MouseOutsideBounds(&m_mousedownpos, mousex, mousey, textdim.x, object->font[i]->get_yline()))
                    {
                        object->findhigh[i] = dir;
                        object->currentList = i;

                        Menu_RunInput_FileSelect_MovementVerify(object);

                        m_mousecaught = 1;
                        selected = 1;
                    }
                }
            }

            y += object->font[i]->get_yline() + object->getMarginBottom(i);
        }

        Menu_RunScrollbar(cm, object->format[i], y_upper + totalHeight, &object->scrollPos[i], MenuFileSelect_scrollbar_rightedge[i], origin);
    }
}

Menu_PreDraw(cm->menuID, NULL, origin);

if (object->title != NoTitle)
    Menu_DrawTopBarCaption(object->title, origin);

if (selected)
{
    Menu_RunInput_FileSelect_Select(object);

    S_PlaySound(fileSelectSound);

    m_mousecaught = 1;
}
