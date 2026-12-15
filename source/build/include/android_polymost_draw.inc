#ifdef __ANDROID__
    auto const modeActive = videoGetRenderMode();
    if (!persistentStreamBuffer && (modeActive == REND_POLYMOST || (androidPolymerUseClientArrays && modeActive == REND_POLYMER)))
    {
        // GL4ES consumes client arrays at draw time. Avoid updating the shared VBO per polygon.
        buildgl_bindBuffer(GL_ARRAY_BUFFER, 0);
        glClientActiveTexture(GL_TEXTURE0);
        glVertexPointer(3, GL_FLOAT, 5*sizeof(float), drawpolyVerts);
        glTexCoordPointer(2, GL_FLOAT, 5*sizeof(float), drawpolyVerts+3);
#ifdef USE_GLEXT
        if (r_detailmapping)
        {
            glClientActiveTexture(GL_TEXTURE3);
            glTexCoordPointer(2, GL_FLOAT, 5*sizeof(float), drawpolyVerts+3);
        }
        if (r_glowmapping)
        {
            glClientActiveTexture(GL_TEXTURE4);
            glTexCoordPointer(2, GL_FLOAT, 5*sizeof(float), drawpolyVerts+3);
        }
        glClientActiveTexture(GL_TEXTURE0);
#endif
        glDrawArrays(mode, 0, drawpolyVertsCnt);
        drawpolyVertsCnt = 0;
        polymost_resetVertexPointers();
        return;
    }
#endif
