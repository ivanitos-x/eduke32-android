
    {
        //1 << PR_BIT_HEADER,
        // vert_def
        "#version 120\n"
        PR_RECT_EXTENSION
        "\n",
        // vert_prog
        "",
        // frag_def
        "#version 120\n"
        PR_RECT_EXTENSION
        "\n",
        // frag_prog
        "",
    },
    {
        //1 << PR_BIT_ANIM_INTERPOLATION,
        // vert_def
        "attribute vec4 nextFrameData;\n"
        "attribute vec4 nextFrameNormal;\n"
        "uniform float frameProgress;\n"
        "\n",
        // vert_prog
        "  vec4 currentFramePosition;\n"
        "  vec4 nextFramePosition;\n"
        "\n"
        "  currentFramePosition = curVertex * -(frameProgress - 1.0);\n"
        "  nextFramePosition = nextFrameData * frameProgress;\n"
        "  curVertex = currentFramePosition + nextFramePosition;\n"
        "\n"
        "  currentFramePosition = vec4(curNormal, 1.0) * -(frameProgress - 1.0);\n"
        "  nextFramePosition = nextFrameNormal * frameProgress;\n"
        "  curNormal = vec3(currentFramePosition + nextFramePosition);\n"
        "\n",
        // frag_def
        "",
        // frag_prog
        "",
    },
    {
        //1 << PR_BIT_LIGHTING_PASS,
        // vert_def
        "",
        // vert_prog
        "",
        // frag_def
        "#define PR_LIGHTING_PASS\n"
        "\n",
        // frag_prog
        "  result = vec4(0.0, 0.0, 0.0, 1.0);\n"
        "\n",
    },
    {
        //1 << PR_BIT_NORMAL_MAP,
        // vert_def
        "attribute vec3 T;\n"
        "attribute vec3 B;\n"
        "attribute vec3 N;\n"
        "uniform vec3 eyePosition;\n"
        "varying vec3 tangentSpaceEyeVec;\n"
        "\n"
        "#define PR_USE_NORMAL_MAP\n"
        "\n",
        // vert_prog
        "  TBN = mat3(T, B, N);\n"
        "  tangentSpaceEyeVec = eyePosition - vec3(curVertex);\n"
        "  tangentSpaceEyeVec = TBN * tangentSpaceEyeVec;\n"
        "\n",
        // frag_def
        "uniform sampler2D normalMap;\n"
        "uniform vec2 normalBias;\n"
        "varying vec3 tangentSpaceEyeVec;\n"
        "\n"
        "#define PR_USE_NORMAL_MAP\n"
        "\n",
        // frag_prog
        "  vec4 normalStep;\n"
        "  float biasedHeight;\n"
        "\n"
        "  eyeVec = normalize(tangentSpaceEyeVec);\n"
        "\n"
        "  for (int i = 0; i < 4; i++) {\n"
        "    normalStep = texture2D(normalMap, commonTexCoord.st);\n"
        "    biasedHeight = normalStep.a * normalBias.x - normalBias.y;\n"
        "    commonTexCoord += (biasedHeight - commonTexCoord.z) * normalStep.z * eyeVec;\n"
        "  }\n"
        "\n"
        "  normalTexel = texture2D(normalMap, commonTexCoord.st);\n"
        "\n",
    },
    {
        //1 << PR_BIT_ART_MAP,
        // vert_def
        "varying vec3 horizDistance;\n"
        "\n",
        // vert_prog
        "  gl_TexCoord[0] = gl_MultiTexCoord0;\n"
        "  horizDistance = vec3(gl_ModelViewMatrix * curVertex);\n"
        "\n",
        // frag_def
        "uniform sampler2D artMap;\n"
        "uniform sampler2D basePalMap;\n"
        PR_LOOKUP_DECL
        "uniform float shadeOffset;\n"
        "uniform float visibility;\n"
        "varying vec3 horizDistance;\n"
        "\n",
        // frag_prog

        "  float shadeLookup = length(horizDistance) * (1.0 / 1.024) * visibility + shadeOffset;\n"
#ifdef __ANDROID__
        "  float artIndex = floor(texture2D(artMap, commonTexCoord.st).r * 255.0 + 0.5);\n"
#ifdef NBLOOD_ANDROID_RENDER
        // Light passes skip the base alpha write. Reject transparent ART
        // before palette lookup on every sprite pass, including lights.
        "#ifdef PR_SPRITE_MASK\n"
        "  if (artIndex == 255.0) discard;\n"
        "#endif\n"
#endif
        "  float colorIndex = artIndex + 0.5;\n"
        "  vec3 texelNear; vec3 texelFar;\n"
        "#ifdef PR_PACKED_PALETTE\n"
        "    texelNear = texture2D(lookupMap, vec2(colorIndex, floor(shadeLookup) + 0.5) * lookupScale).rgb;\n"
        "    texelFar = texture2D(lookupMap, vec2(colorIndex, floor(shadeLookup + 1.0) + 0.5) * lookupScale).rgb;\n"
        "    diffuseTexel.rgb = texture2D(lookupMap, vec2(colorIndex, 0.5) * lookupScale).rgb;\n"
        "#else\n"
        PR_LOOKUP_SAMPLE
        "    colorIndexNear = (floor(colorIndexNear * 255.0 + 0.5) + 0.5) / 256.0;\n"
        "    colorIndexFar = (floor(colorIndexFar * 255.0 + 0.5) + 0.5) / 256.0;\n"
        "    colorIndexFullbright = (floor(colorIndexFullbright * 255.0 + 0.5) + 0.5) / 256.0;\n"
        "    texelNear = texture2D(basePalMap, vec2(colorIndexNear, 0.5)).rgb;\n"
        "    texelFar = texture2D(basePalMap, vec2(colorIndexFar, 0.5)).rgb;\n"
        "    diffuseTexel.rgb = texture2D(basePalMap, vec2(colorIndexFullbright, 0.5)).rgb;\n"
        "#endif\n"
#else
        "  float colorIndex = texture2D(artMap, commonTexCoord.st).r * 256.0;\n"
        PR_LOOKUP_SAMPLE
        "  vec3 texelNear = texture2D(basePalMap, vec2(colorIndexNear, 0.5)).rgb;\n"
        "  vec3 texelFar = texture2D(basePalMap, vec2(colorIndexFar, 0.5)).rgb;\n"
        "  diffuseTexel.rgb = texture2D(basePalMap, vec2(colorIndexFullbright, 0.5)).rgb;\n"
#endif
        "\n"
        "#ifndef PR_LIGHTING_PASS\n"
        "  result.rgb = mix(texelNear, texelFar, fract(shadeLookup));\n"
#ifdef __ANDROID__
        "  result.a = float(artIndex < 255.0);\n"
#else
        "  result.a = float(colorIndex != 256.0);\n"
#endif
        "#endif\n"
        "\n",
    },
    {
        //1 << PR_BIT_DIFFUSE_MAP,
        // vert_def
        "uniform vec2 diffuseScale;\n"
        "\n",
        // vert_prog
        "  gl_TexCoord[0] = vec4(diffuseScale, 1.0, 1.0) * gl_MultiTexCoord0;\n"
        "\n",
        // frag_def
        "uniform sampler2D diffuseMap;\n"
        "\n",
        // frag_prog
        "  diffuseTexel = texture2D(diffuseMap, commonTexCoord.st);\n"
#ifdef NBLOOD_ANDROID_RENDER
        "#ifdef PR_SPRITE_MASK\n"
        "  if (diffuseTexel.a <= 0.0) discard;\n"
        "#endif\n"
#endif
        "\n",
    },
    {
        //1 << PR_BIT_DIFFUSE_DETAIL_MAP,
        // vert_def
        "uniform vec2 detailScale;\n"
        "varying vec2 fragDetailScale;\n"
        "\n",
        // vert_prog
        "  fragDetailScale = detailScale;\n"
        "#ifndef PR_USE_NORMAL_MAP\n"
        "  gl_TexCoord[1] = vec4(detailScale, 1.0, 1.0) * gl_MultiTexCoord0;\n"
        "#endif\n"
        "\n",
        // frag_def
        "uniform sampler2D detailMap;\n"
        "varying vec2 fragDetailScale;\n"
        "\n",
        // frag_prog
        "#ifndef PR_USE_NORMAL_MAP\n"
        "  diffuseTexel *= texture2D(detailMap, gl_TexCoord[1].st);\n"
        "#else\n"
        "  diffuseTexel *= texture2D(detailMap, commonTexCoord.st * fragDetailScale);\n"
        "#endif\n"
        "  diffuseTexel.rgb *= 2.0;\n"
        "\n",
    },
    {
        //1 << PR_BIT_DIFFUSE_MODULATION,
        // vert_def
        "",
        // vert_prog
        "  gl_FrontColor = gl_Color;\n"
        "\n",
        // frag_def
        "",
        // frag_prog
        "#ifndef PR_LIGHTING_PASS\n"
        "  result *= vec4(gl_Color);\n"
        "#endif\n"
        "\n",
    },
    {
        //1 << PR_BIT_DIFFUSE_MAP2,
        // vert_def
        "",
        // vert_prog
        "",
        // frag_def
        "",
        // frag_prog
        "#ifndef PR_LIGHTING_PASS\n"
        "  result *= diffuseTexel;\n"
        "#endif\n"
        "\n",
    },
    {
        //1 << PR_BIT_HIGHPALOOKUP_MAP,
        // vert_def
        "",
        // vert_prog
        "",
        // frag_def
        "uniform sampler3D highPalookupMap;\n"
        "\n",
        // frag_prog
        "  float highPalScale = 0.9921875; // for 6 bits\n"
        "  float highPalBias = 0.00390625;\n"
        "\n"
        "#ifndef PR_LIGHTING_PASS\n"
        "  result.rgb = texture3D(highPalookupMap, result.rgb * highPalScale + highPalBias).rgb;\n"
        "#endif\n"
        "  diffuseTexel.rgb = texture3D(highPalookupMap, diffuseTexel.rgb * highPalScale + highPalBias).rgb;\n"
        "\n",
    },
    {
        //1 << PR_BIT_SPECULAR_MAP,
        // vert_def
        "",
        // vert_prog
        "",
        // frag_def
        "uniform sampler2D specMap;\n"
        "\n"
        "#define PR_USE_SPECULAR_MAP\n"
        "\n",
        // frag_prog
        "  specTexel = texture2D(specMap, commonTexCoord.st);\n"
        "\n",
    },
    {
        //1 << PR_BIT_SPECULAR_MATERIAL,
        // vert_def
        "",
        // vert_prog
        "",
        // frag_def
        "uniform vec2 specMaterial;\n"
        "#define PR_CUSTOM_SPECULAR\n"
        "\n",
        // frag_prog
        "  specularMaterial = specMaterial;\n"
        "\n",
    },
    {
        //1 << PR_BIT_MIRROR_MAP,
        // vert_def
        "",
        // vert_prog
        "",
        // frag_def
        PR_MIRROR_DECL
        "\n",
        // frag_prog
        "  vec2 mirrorCoords = gl_FragCoord.st;\n"
        "#ifdef PR_USE_NORMAL_MAP\n"
#ifdef __ANDROID__
        "  if (linkedView == 0) mirrorCoords += 100.0 * (normalTexel.rg - 0.5);\n"
#else
        "  mirrorCoords += 100.0 * (normalTexel.rg - 0.5);\n"
#endif
        "#endif\n"
        PR_MIRROR_SAMPLE
#ifdef __ANDROID__
        "  if (linkedView == 0) result = vec4((result.rgb * -(specTexel.a - 1.0)) + (mirrorTexel.rgb * specTexel.rgb * specTexel.a), result.a);\n"
#else
        "  result = vec4((result.rgb * -(specTexel.a - 1.0)) + (mirrorTexel.rgb * specTexel.rgb * specTexel.a), result.a);\n"
#endif
        "\n",
    },
    {
        //1 << PR_BIT_FOG,
        // vert_def
        "",
        // vert_prog
        "",
        // frag_def
#ifdef PR_LINEAR_FOG
        "uniform bool linearFog;\n"
#endif
        "",
        // frag_prog
        "  float fogFactor;\n"
        "  float fragDepth = gl_FragCoord.z / gl_FragCoord.w;\n"
#ifdef PR_LINEAR_FOG
        "  if (!linearFog) {\n"
#endif
        "    fragDepth *= fragDepth;\n"
        "    fogFactor = exp2(-gl_Fog.density * gl_Fog.density * fragDepth * 1.442695);\n"
#ifdef PR_LINEAR_FOG
        "  } else {\n"
        "    fogFactor = gl_Fog.scale * (gl_Fog.end - fragDepth);\n"
        "    fogFactor = clamp(fogFactor, 0.0, 1.0);"
        "  }\n"
#endif
        "  result.rgb = mix(gl_Fog.color.rgb, result.rgb, fogFactor);\n"
        "\n",
    },
    {
        //1 << PR_BIT_GLOW_MAP,
        // vert_def
        "",
        // vert_prog
        "",
        // frag_def
        "uniform sampler2D glowMap;\n"
        "\n",
        // frag_prog
        "  vec4 glowTexel = texture2D(glowMap, commonTexCoord.st);\n"
        "  result = vec4((result.rgb * -(glowTexel.a - 1.0)) + (glowTexel.rgb * glowTexel.a), result.a);\n"
        "\n",
    },
    {
        //1 << PR_BIT_PROJECTION_MAP,
        // vert_def
        "uniform mat4 shadowProjMatrix;\n"
        "\n",
        // vert_prog
        "  gl_TexCoord[2] = shadowProjMatrix * curVertex;\n"
        "\n",
        // frag_def
        "",
        // frag_prog
        "",
    },
    {
        //1 << PR_BIT_SHADOW_MAP,
        // vert_def
        "",
        // vert_prog
        "",
        // frag_def
#ifdef __ANDROID__
        "uniform sampler2D shadowMap;\n"
        "\n",
        // frag_prog
        "  vec4 shadowCoord = gl_TexCoord[2];\n"
        "  if (shadowCoord.w > 0.0) {\n"
        "    vec3 shadowUVW = shadowCoord.xyz / shadowCoord.w;\n"
        "    if (all(greaterThanEqual(shadowUVW, vec3(0.0))) && all(lessThanEqual(shadowUVW, vec3(1.0))))\n"
        "      shadowResult = step(shadowUVW.z - 0.001, texture2D(shadowMap, shadowUVW.xy).r);\n"
        "  }\n"
#else
        "uniform sampler2DShadow shadowMap;\n"
        "\n",
        // frag_prog
        "  shadowResult = shadow2DProj(shadowMap, gl_TexCoord[2]).a;\n"
#endif
        "\n",
    },
    {
        //1 << PR_BIT_LIGHT_MAP,
        // vert_def
        "",
        // vert_prog
        "",
        // frag_def
        "uniform sampler2D lightMap;\n"
        "\n",
        // frag_prog
        "  lightTexel = texture2D(lightMap, vec2(gl_TexCoord[2].s, -gl_TexCoord[2].t) / gl_TexCoord[2].q).rgb;\n"
        "\n",
    },
    {
        //1 << PR_BIT_SPOT_LIGHT,
        // vert_def
        "",
        // vert_prog
        "",
        // frag_def
        "uniform vec3 spotDir;\n"
        "uniform vec2 spotRadius;\n"
        "#define PR_SPOTLIGHT\n"
        "\n",
        // frag_prog
        "  spotVector = spotDir;\n"
        "  spotCosRadius = spotRadius;\n"
        "\n",
    },
    {
        //1 << PR_BIT_POINT_LIGHT,
        // vert_def
        "varying vec3 vertexNormal;\n"
        "varying vec3 eyeVector;\n"
        "varying vec3 lightVector;\n"
        "varying vec3 tangentSpaceLightVector;\n"
        "\n",
        // vert_prog
        "  vec3 vertexPos = vec3(gl_ModelViewMatrix * curVertex);\n"
        "  eyeVector = -vertexPos;\n"
        "  lightVector = gl_LightSource[0].ambient.rgb - vertexPos;\n"
        "\n"
        "#ifdef PR_USE_NORMAL_MAP\n"
        "  tangentSpaceLightVector = gl_LightSource[0].specular.rgb - vec3(curVertex);\n"
        "  tangentSpaceLightVector = TBN * tangentSpaceLightVector;\n"
        "#else\n"
        "  vertexNormal = normalize(gl_NormalMatrix * curNormal);\n"
        "#endif\n"
        "\n",
        // frag_def
        "varying vec3 vertexNormal;\n"
        "varying vec3 eyeVector;\n"
        "varying vec3 lightVector;\n"
        "varying vec3 tangentSpaceLightVector;\n"
        "\n",
        // frag_prog
        "  vec3 L = normalize(lightVector);\n"
        "  float pointLightDistance = dot(lightVector,lightVector);\n"
        "  float lightAttenuation = clamp(-(gl_LightSource[0].linearAttenuation * pointLightDistance - 1.0), 0.0, 1.0);\n"
        "  float spotAttenuation = 1.0;\n"
        "\n"
        "#ifdef PR_SPOTLIGHT\n"
        "  float spotCosAngle = dot(-L, normalize(spotVector));\n"
        "  spotAttenuation = clamp((spotCosAngle - spotCosRadius.x) * spotCosRadius.y, 0.0, 1.0);\n"
        "#endif\n"
#ifdef __ANDROID__
        "  if (lightAttenuation * spotAttenuation > 0.0) {\n"
#endif
        "#ifdef PR_USE_NORMAL_MAP\n"
        "  vec3 E = eyeVec;\n"
        "  vec3 N = normalize(2.0 * (normalTexel.rgb - 0.5));\n"
        "  L = normalize(tangentSpaceLightVector);\n"
        "#else\n"
        "  vec3 E = normalize(eyeVector);\n"
        "#ifdef PR_FAST_LIGHT_MATH\n"
        "  vec3 N = vertexNormal;\n"
        "#else\n"
        "  vec3 N = normalize(vertexNormal);\n"
        "#endif\n"
        "#endif\n"
        "\n"
        "  float NdotL = max(dot(N, L), 0.0);\n"
        "  vec3 R = reflect(-L, N);\n"
        "  vec3 lightDiffuse = gl_Color.a * shadowResult * lightTexel *\n"
        "                 gl_LightSource[0].diffuse.rgb * lightAttenuation * spotAttenuation;\n"
        "  result += vec4(lightDiffuse * diffuseTexel.a * diffuseTexel.rgb * NdotL, 0.0);\n"
        "\n"
        "#ifndef PR_USE_SPECULAR_MAP\n"
        "  specTexel.rgb = diffuseTexel.rgb * diffuseTexel.a;\n"
        "#endif\n"
        "\n"
        "#if defined(PR_FAST_LIGHT_MATH) && !defined(PR_USE_SPECULAR_MAP) && !defined(PR_CUSTOM_SPECULAR)\n"
        "  float specBase = max(dot(R, E), 0.0);\n"
        "  float spec2 = specBase * specBase;\n"
        "  float spec4 = spec2 * spec2;\n"
        "  float spec8 = spec4 * spec4;\n"
        "  float lightSpecular = ((spec8 * spec4) * spec2) * specBase;\n"
        "#else\n"
        "  float lightSpecular = pow( max(dot(R, E), 0.0), specularMaterial.x * specTexel.a) * specularMaterial.y;\n"
        "#endif\n"
        "  result += vec4(lightDiffuse * specTexel.rgb * lightSpecular, 0.0);\n"
#ifdef __ANDROID__
        "  }\n"
#endif
        "\n",
    },
    {
        //1 << PR_BIT_FAST_LIGHT_MATH,
        "", "", "#define PR_FAST_LIGHT_MATH\n", "",
    },
    {
        //1 << PR_BIT_PACKED_PALETTE,
        "", "", "#define PR_PACKED_PALETTE\n", "",
    },
    {
#ifdef NBLOOD_ANDROID_RENDER
        "", "", "#define PR_SPRITE_MASK\n", "",
    },
    {
#endif
        //1 << PR_BIT_FOOTER,
        // vert_def
        "void main(void)\n"
        "{\n"
        "  vec4 curVertex = gl_Vertex;\n"
        "  vec3 curNormal = gl_Normal;\n"
        "  mat3 TBN;\n"
        "\n"
        "  gl_TexCoord[0] = gl_MultiTexCoord0;\n"
        "\n",
        // vert_prog
        "  gl_Position = gl_ModelViewProjectionMatrix * curVertex;\n"
        "}\n",
        // frag_def
        "uniform vec4 u_colorCorrection;\n"
        "const vec4 c_vec4_luma_709 = vec4(0.2126, 0.7152, 0.0722, 0.0);\n"
        "const vec2 c_vec2_zero_one = vec2(0.0, 1.0);\n"
        "void main(void)\n"
        "{\n"
        "  vec3 commonTexCoord = vec3(gl_TexCoord[0].st, 0.0);\n"
        "  vec4 result = vec4(1.0, 1.0, 1.0, 1.0);\n"
        "  vec4 diffuseTexel = vec4(1.0, 1.0, 1.0, 1.0);\n"
        "  vec4 specTexel = vec4(1.0, 1.0, 1.0, 1.0);\n"
        "  vec4 normalTexel;\n"
        "  vec3 eyeVec;\n"
        "  vec3 spotVector;\n"
        "  vec2 spotCosRadius;\n"
        "  float shadowResult = 1.0;\n"
        "  vec2 specularMaterial = vec2(15.0, 1.0);\n"
        "  vec3 lightTexel = vec3(1.0, 1.0, 1.0);\n"
        "\n",
        // frag_prog
        "  vec4 v_cc = vec4(u_colorCorrection.x - 1.0, 0.5 * -(u_colorCorrection.y - 1.0), -(u_colorCorrection.z - 1.0), 1.0);\n"
        "  gl_FragColor =\n"
        "               mat4(c_vec2_zero_one.yxxx, c_vec2_zero_one.xyxx, c_vec2_zero_one.xxyx, v_cc.xxxw) *\n"
        "#ifndef PR_LIGHTING_PASS\n"
        "               mat4(u_colorCorrection.ywww, u_colorCorrection.wyww, u_colorCorrection.wwyw, v_cc.yyyw) *\n"
        "#endif\n"
        "               mat4((c_vec4_luma_709.xxxw * v_cc.z) + u_colorCorrection.zwww,\n"
        "                      (c_vec4_luma_709.yyyw * v_cc.z) + u_colorCorrection.wzww,\n"
        "                      (c_vec4_luma_709.zzzw * v_cc.z) + u_colorCorrection.wwzw,\n"
        "                      c_vec2_zero_one.xxxy) *\n"
        "               result;\n"
#ifdef __ANDROID__
        "#ifdef PR_LINKED_VIEW\n"
        "  if (linkedView == 2) gl_FragColor = vec4(mirrorTexel.rgb, 1.0);\n"
        "  else if (linkedView == 1) gl_FragColor = vec4(mix(mirrorTexel.rgb, gl_FragColor.rgb, result.a), 1.0);\n"
        "#endif\n"
#endif
        "}\n",
    }
