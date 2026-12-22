# Polymer linked-room water (0.16.12 Debug / 203)

Shadow Warrior uses native FAF floor/ceiling room links and CEILING_FLOOR_PIC_OVERRIDE tags. Keep these game-specific and read-only; do not make all water-textured planes translucent. The shared Polymer draws the linked view into a full-size RGBA FBO and composites it on explicitly registered surfaces using map translucency. Opaque world geometry, sky, sprites and mirrors retain their normal passes. Reset the registered surfaces each frame; free targets on renderer uninit.

Build 202 failed on POCO M5 (Wanton Destruction): target allocation status 0x0. Build 203 uses isolated RGBA allocation with a depth renderbuffer, explicit GL error boundary, completeness validation, bounded retries and depth-texture fallback. User confirmed that water works on 2026-12-22 at 16:52 Kyiv. Native log from fresh 203 session:

```
Polymer linked-room allocation 2408x1080: priorGL=0x502 rgba=0x0 depthRB=0x0 attachment=0x0 FBO=0x8cd5
Polymer linked-room target ready 2408x1080 fbo=4 color=1869
Polymer linked-room composed color=1869 alpha=85
```

The stale GL_INVALID_OPERATION was present BEFORE allocation; new allocation and attachment reported GL_NO_ERROR, and the FBO was complete. The successful compositing log and visual user confirmation establish the fix for this test case. Do not assert that every map, renderer switch or other game is tested. For future games, add game-specific linked-sector adapters and a graphics toggle only for valid corresponding upper/lower rooms; do not blindly use water tile IDs. Keep existing Classic/Polymost behavior and original data unchanged.
