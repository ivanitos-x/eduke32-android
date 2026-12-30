#pragma once
namespace AndroidSWFAF {
enum PortalKind : unsigned { None=0, Water=1, Opaque=2 };
inline constexpr PortalKind classify(bool nativeMirror,bool overrideFound,bool translucent)
{
    return !nativeMirror ? None : translucent ? Water : overrideFound ? None : Opaque;
}
}
