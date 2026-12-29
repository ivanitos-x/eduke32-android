# Apply only to the generated NBlood presentation function, after its existing
# renderer hooks. All lifecycle events, frame pacing and GL setup remain local.
function(nblood_guard_frame_admission source_var)
    set(source "${${source_var}}")
    string(FIND "${source}" "void videoShowFrame(int32_t w)\n{" start)
    if(start LESS 0)
        message(FATAL_ERROR "NBlood frame admission function missing")
    endif()
    string(SUBSTRING "${source}" ${start} -1 tail)
    string(FIND "${tail}" "\n}\n" frame_end)
    if(frame_end LESS 0)
        message(FATAL_ERROR "NBlood frame admission boundary missing")
    endif()
    math(EXPR frame_length "${frame_end}+3")
    string(SUBSTRING "${tail}" 0 ${frame_length} frame)
    string(SUBSTRING "${tail}" ${frame_length} -1 suffix)
    string(SUBSTRING "${source}" 0 ${start} prefix)
    # Fail on any structural upstream change rather than partially applying a gate.
    macro(nblood_frame_replace old new)
        string(FIND "${frame}" "${old}" anchor)
        if(anchor LESS 0)
            message(FATAL_ERROR "NBlood frame admission anchor missing: ${old}")
        endif()
        string(REPLACE "${old}" "${new}" frame "${frame}")
    endmacro()
    nblood_frame_replace("    if (mobile_halted) return;" [=[    if (mobile_halted || !appactive) return;
    uint64_t const frameToken = SDL_AndroidDrawableToken();
    if (!frameToken) return;]=])
    nblood_frame_replace([=[            MICROPROFILE_SCOPEI("Engine", "glFinish", MP_GREEN);
            glFinish();]=] [=[            MICROPROFILE_SCOPEI("Engine", "glFinish", MP_GREEN);
            if (SDL_AndroidDrawableToken() != frameToken) return;
            glFinish();]=])
    nblood_frame_replace([=[            androidTracePresent();
            SDL_GL_SwapWindow(sdl_window);]=] [=[            if (SDL_AndroidDrawableToken() != frameToken) return;
            androidTracePresent();
            if (SDL_AndroidDrawableToken() != frameToken) return;
            SDL_GL_SwapWindow(sdl_window);]=])
    nblood_frame_replace([=[        if (r_glfinish == 1 && r_finishbeforeswap == 0 && vsync_renderlayer != 2)]=] [=[        if (SDL_AndroidDrawableToken() != frameToken) return;
        if (r_glfinish == 1 && r_finishbeforeswap == 0 && vsync_renderlayer != 2)]=])
    nblood_frame_replace([=[            MICROPROFILE_SCOPEI("Engine", "glFinish2", MP_GREEN4);
            glFinish();]=] [=[            MICROPROFILE_SCOPEI("Engine", "glFinish2", MP_GREEN4);
            if (SDL_AndroidDrawableToken() != frameToken) return;
            glFinish();
            if (SDL_AndroidDrawableToken() != frameToken) return;]=])
    nblood_frame_replace([=[        if (w != -1)]=] [=[        if (SDL_AndroidDrawableToken() != frameToken) return;
        if (w != -1)]=])
    nblood_frame_replace([=[    if (offscreenrendering) return;]=] [=[    if (offscreenrendering) return;
    if (SDL_AndroidDrawableToken() != frameToken) return;]=])
    nblood_frame_replace([=[    if (SDL_UpdateWindowSurface(sdl_window))
    {]=] [=[    if (SDL_AndroidDrawableToken() != frameToken) return;
    if (SDL_UpdateWindowSurface(sdl_window))
    {
        if (SDL_AndroidDrawableToken() != frameToken) return;]=])
    set(${source_var} "${prefix}${frame}${suffix}" PARENT_SCOPE)
endfunction()

