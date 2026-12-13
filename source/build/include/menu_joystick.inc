    // Keep generated menus within their fixed storage for unusual devices.
    int const numButtons = clamp(joystick.numButtons, 0, MAXJOYBUTTONS);
    int const maxHats = (MAXJOYBUTTONSANDHATS - numButtons) / 4;
    int const numHats = clamp(joystick.numHats, 0, maxHats);
    int const numAxes = clamp(joystick.numAxes, 0, MAXJOYAXES);
    int const buttonHatCount = numButtons + 4 * numHats;
    int const availableTriggers = clamp(numAxes - 4, 0, 2);
    int const triggerCount = joystick.isGameController
                           ? min(availableTriggers, MAXJOYBUTTONSANDHATS - buttonHatCount) : 0;
    int const bindingCount = buttonHatCount + triggerCount;

    for (int i = 0; i < bindingCount; ++i)
    {
        MEL_JOYSTICKBTNS[i] = &ME_JOYSTICKBTNS[i];
        ME_JOYSTICKBTNS[i] = ME_MOUSEJOYSETUPBTNS_TEMPLATE;
        ME_JOYSTICKBTNS[i].entry = &MEO_JOYSTICKBTNS[i];
        MEO_JOYSTICKBTNS[i] = MEO_MOUSEJOYSETUPBTNS_TEMPLATE;

        if (i < numButtons)
        {
            if (i == CONTROLLER_BUTTON_START || !joyHasButton(i))
            {
                ME_JOYSTICKBTNS[i].flags = MEF_Hidden;
                continue;
            }

            auto const name = joyGetName(1, i);
            if (name)
                Bstrncpyz(MenuJoystickNames[i], name, MAXJOYBUTTONSTRINGLENGTH);
            else
                Bsnprintf(MenuJoystickNames[i], MAXJOYBUTTONSTRINGLENGTH, "Button %d", i + 1);
        }
        else if (i < buttonHatCount)
        {
            int const hatDirection = i - numButtons;
            Bsnprintf(MenuJoystickNames[i], MAXJOYBUTTONSTRINGLENGTH, "Hat %d %s", hatDirection / 4,
                      MenuJoystickHatDirections[hatDirection % 4]);
        }
        else
        {
            int const triggerIndex = i - buttonHatCount;
            int const axis = triggerIndex + 4;
            auto const name = joyGetName(0, axis);
            if (name)
                Bstrncpyz(MenuJoystickNames[i], name, MAXJOYBUTTONSTRINGLENGTH);
            else
                Bsnprintf(MenuJoystickNames[i], MAXJOYBUTTONSTRINGLENGTH, "Trigger %d", triggerIndex + 1);
        }

        ME_JOYSTICKBTNS[i].name = MenuJoystickNames[i];

        if (i < buttonHatCount)
            MEO_JOYSTICKBTNS[i].data = &ud.config.JoystickFunctions[i][0];
        else
            MEO_JOYSTICKBTNS[i].data = &ud.config.JoystickDigitalFunctions[i - buttonHatCount + 4][1];
    }

    M_JOYSTICKBTNS.numEntries = bindingCount;

    for (int i = 0; i < numAxes; ++i)
    {
        auto const name = joyGetName(0, i);
        ME_JOYSTICKAXES[i] = ME_JOYSTICKAXES_TEMPLATE;
        if (name)
            Bstrncpyz(MenuJoystickAxes[i], name, MAXJOYBUTTONSTRINGLENGTH);
        else
            Bsnprintf(MenuJoystickAxes[i], MAXJOYBUTTONSTRINGLENGTH, "Axis %d", i + 1);
        ME_JOYSTICKAXES[i].name = MenuJoystickAxes[i];
        MEL_JOYSTICKAXES[i] = &ME_JOYSTICKAXES[i];
    }
    M_JOYSTICKAXES.numEntries = numAxes;
