#pragma once
#include <stdint.h>

extern "C" int32_t AndroidMhkToken(char const *text);

namespace mhk
{
    enum : int32_t
    {
        T_SPRITE = 0,
        T_ANGOFF,
        T_NOMODEL,
        T_NOANIM,
        T_PITCH,
        T_ROLL,
        T_MDPIVOTXOFF,
        T_MDPIVOTYOFF,
        T_MDPIVOTZOFF,
        T_MDPOSITIONXOFF,
        T_MDPOSITIONYOFF,
        T_MDPOSITIONZOFF,
        T_AWAY1,
        T_AWAY2,
        T_MHKRESET,
        T_LIGHT,
    };

    // Inline names avoid a dynamic relocation per alias on Android.
    static inline int32_t lookup(char const *text)
    {
        static constexpr struct { char name[16]; int8_t id; } commands[] =
        {
            { "sprite",         T_SPRITE },
            { "angleoff",       T_ANGOFF },
            { "angoff",         T_ANGOFF },
            { "notmd2",         T_NOMODEL },
            { "notmd3",         T_NOMODEL },
            { "notmd",          T_NOMODEL },
            { "nomd2anim",      T_NOANIM },
            { "nomd3anim",      T_NOANIM },
            { "nomdanim",       T_NOANIM },
            { "pitch",          T_PITCH },
            { "roll",           T_ROLL },
            { "mdxoff",         T_MDPIVOTXOFF },
            { "mdyoff",         T_MDPIVOTYOFF },
            { "mdzoff",         T_MDPIVOTZOFF },
            { "mdpivxoff",      T_MDPIVOTXOFF },
            { "mdpivyoff",      T_MDPIVOTYOFF },
            { "mdpivzoff",      T_MDPIVOTZOFF },
            { "mdpivotxoff",    T_MDPIVOTXOFF },
            { "mdpivotyoff",    T_MDPIVOTYOFF },
            { "mdpivotzoff",    T_MDPIVOTZOFF },
            { "mdposxoff",      T_MDPOSITIONXOFF },
            { "mdposyoff",      T_MDPOSITIONYOFF },
            { "mdposzoff",      T_MDPOSITIONZOFF },
            { "mdpositionxoff", T_MDPOSITIONXOFF },
            { "mdpositionyoff", T_MDPOSITIONYOFF },
            { "mdpositionzoff", T_MDPOSITIONZOFF },
            { "away1",          T_AWAY1 },
            { "away2",          T_AWAY2 },
            { "mhkreset",       T_MHKRESET },
            { "light",          T_LIGHT },
        };
        for (auto const &cmd : commands)
            if (!Bstrcasecmp(text, cmd.name)) return cmd.id;
        return -1;
    }
}
