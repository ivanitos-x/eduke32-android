#ifdef __ANDROID__
# define PR_RECT_EXTENSION ""
# define PR_LOOKUP_DECL "uniform sampler2D lookupMap;\nuniform vec2 lookupScale;\n"
# define PR_LOOKUP_SAMPLE "  float colorIndexNear = texture2D(lookupMap, vec2(colorIndex, floor(shadeLookup) + 0.5) * lookupScale).r;\n" \
                         "  float colorIndexFar = texture2D(lookupMap, vec2(colorIndex, floor(shadeLookup + 1.0) + 0.5) * lookupScale).r;\n" \
                         "  float colorIndexFullbright = texture2D(lookupMap, vec2(colorIndex, 0.5) * lookupScale).r;\n"
# define PR_MIRROR_DECL "uniform sampler2D mirrorMap;\nuniform vec2 mirrorScale;\nuniform bool linkedView;\n#define PR_LINKED_VIEW\n"
# define PR_MIRROR_SAMPLE "  vec4 mirrorTexel = texture2D(mirrorMap, mirrorCoords * mirrorScale);\n"
#else
# define PR_RECT_EXTENSION "#extension GL_ARB_texture_rectangle : enable\n"
# define PR_LOOKUP_DECL "uniform sampler2DRect lookupMap;\n"
# define PR_LOOKUP_SAMPLE "  float colorIndexNear = texture2DRect(lookupMap, vec2(colorIndex, floor(shadeLookup))).r;\n" \
                         "  float colorIndexFar = texture2DRect(lookupMap, vec2(colorIndex, floor(shadeLookup + 1.0))).r;\n" \
                         "  float colorIndexFullbright = texture2DRect(lookupMap, vec2(colorIndex, 0.0)).r;\n"
# define PR_MIRROR_DECL "uniform sampler2DRect mirrorMap;\n"
# define PR_MIRROR_SAMPLE "  vec4 mirrorTexel = texture2DRect(mirrorMap, mirrorCoords);\n"
#endif
