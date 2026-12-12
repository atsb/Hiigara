#include "graphics.h"

#ifdef __ANDROID__
/* The Android build is currently GLES 1.1 (the Homeworld fixed-function
 * renderer). Shader-based desktop HDR/bloom cannot run in this context.
 * Provide real, low-cost, fixed-function emissive ship/weapon highlights,
 * environment lighting and quality settings until a GLES 3.x renderer exists.
 * No desktop-only gl_FragColor, FBO or GL 2.1 functions are called here. */
#include <SDL3/SDL.h>
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "File.h"
#include "glinc.h"

static int gHalos = 1, gVsync = 1, gBilinear = 0;
static float gHaloStrength = 0.25f;
static float gWeaponLight = 0.25f;
static float gEnvironment = 0.10f, gStar = 0.10f;
static float gDetail = 1.5f, gDrawDistance = 1.0f;
static int gSceneActive;

static void gConfigLine(char *line)
{
    char name[80], *end;
    double v;
    size_t n = 0;
    while (isspace((unsigned char)*line)) ++line;
    if (!*line || *line == ';' || *line == '#' || *line == '[') return;
    while (line[n] && !isspace((unsigned char)line[n]) && line[n] != '=' && n < sizeof(name)-1) {
        name[n] = line[n]; ++n;
    }
    name[n] = '\0';
    line += n;
    while (isspace((unsigned char)*line) || *line == '=') ++line;
    v = strtod(line, &end);
    if (end == line || !isfinite(v)) return;
    while (isspace((unsigned char)*end)) ++end;
    if (*end && *end != ';' && *end != '#') return;
    if (!SDL_strcasecmp(name, "EngineHalos") && (v == 0 || v == 1)) gHalos = (int)v;
    else if (!SDL_strcasecmp(name, "EngineHaloStrength") && v >= 0 && v <= 0.5) gHaloStrength = (float)v;
    else if (!SDL_strcasecmp(name, "WeaponLightStrength") && v >= 0 && v <= 0.5) gWeaponLight = (float)v;
    else if (!SDL_strcasecmp(name, "EnvironmentLightStrength") && v >= 0 && v <= 0.3) gEnvironment = (float)v;
    else if (!SDL_strcasecmp(name, "StarLightStrength") && v >= 0 && v <= 0.5) gStar = (float)v;
    else if (!SDL_strcasecmp(name, "ObjectDetailMultiplier") && v >= 0.5 && v <= 6) gDetail = (float)v;
    else if (!SDL_strcasecmp(name, "RenderDistanceMultiplier") && v >= 1 && v <= 2) gDrawDistance = (float)v;
    else if (!SDL_strcasecmp(name, "MenuBilinear") && (v == 0 || v == 1)) gBilinear = (int)v;
    else if (!SDL_strcasecmp(name, "VSync") && (v == 0 || v == 1)) gVsync = (int)v;
}

void hwGraphicsReadConfig(void)
{
    char path[1024], line[256];
    FILE *cfg;
    int graphics = 0;
    gHalos = gVsync = 1; gBilinear = 0;
    gHaloStrength = 0.25f; gWeaponLight = 0.25f;
    gEnvironment = gStar = 0.10f; gDetail = 1.5f; gDrawDistance = 1.0f;
    SDL_snprintf(path, sizeof(path), "%sHomeworld.cfg", fileUserSettingsPath);
    cfg = fopen(path, "r");
    if (!cfg) return;
    while (fgets(line, sizeof(line), cfg)) {
        char *p = line;
        while (isspace((unsigned char)*p)) ++p;
        if (*p == '[') {
            ++p;
            char *end = strchr(p, ']');
            if (end) *end = '\0';
            graphics = end && (!SDL_strcasecmp(p, "graphics options") ||
                               !SDL_strcasecmp(p, "graphics"));
        } else if (graphics) gConfigLine(p);
    }
    fclose(cfg);
    SDL_Log("GLES1 enhancements: halos=%d weapon=%.2f ambient=%.2f (HDR/bloom require GLES3)",
            gHalos, gWeaponLight, gEnvironment);
}
void hwGraphicsWriteConfig(FILE *file)
{
    if (!file) return;
    fprintf(file, "; GLES1-compatible scene enhancements\n");
    fprintf(file, "EngineHalos    %d\nEngineHaloStrength    %.3f\n", gHalos, gHaloStrength);
    fprintf(file, "WeaponLightStrength    %.3f\nEnvironmentLightStrength    %.3f\n",gWeaponLight,gEnvironment);
    fprintf(file, "StarLightStrength    %.3f\nObjectDetailMultiplier    %.3f\n",gStar,gDetail);
    fprintf(file, "RenderDistanceMultiplier    %.3f\nMenuBilinear    %d\nVSync    %d\n",
            gDrawDistance,gBilinear,gVsync);
}
void hwGraphicsShutdown(void) { gSceneActive = 0; }
int hwGraphicsAntiAliasing(void) { return 0; }
int hwGraphicsVSync(void) { return gVsync; }
/* GLES1 cannot perform a shader bright-pass or HDR tone mapping. */
void catSDLSceneBloom(void) {}
void catSDLSceneHDRBegin(void) {}
void catSDLSceneHDRPromote(void) {}
void catSDLSceneEffectsBegin(float nearPlane,float farPlane)
{
    (void)nearPlane; (void)farPlane;
    gSceneActive = 1;
}
void catSDLSceneDepthCapture(void) {}
void catSDLSoftParticleBegin(void) {}
void catSDLSoftParticleEnd(void) {}
void catSDLTextureSampling(void) {}
void catSDLTextureUpdated(void) {}

/* View-facing radial emission rendered entirely using GLES1 client arrays via
 * the existing android_gles.c glBegin adapter. Preserve the engine's states. */
void catSDLDrawEngineHalo(const float *p,float radius,const float *c,float throttle)
{
    GLfloat m[16], previousColor[4];
    GLboolean depthWrite;
    GLint srcBlend, dstBlend;
    GLboolean lighting, texture, fog, cull, alphaTest, blending;
    int i;
    float gain = gHaloStrength * throttle;
    if (!gSceneActive || !gHalos || !p || !c || radius <= 0 || gain <= 0) return;
    glGetFloatv(GL_MODELVIEW_MATRIX, m);
    glGetFloatv(GL_CURRENT_COLOR, previousColor);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
    glGetIntegerv(GL_BLEND_SRC, &srcBlend);
    glGetIntegerv(GL_BLEND_DST, &dstBlend);
    lighting = glIsEnabled(GL_LIGHTING);
    texture = glIsEnabled(GL_TEXTURE_2D);
    fog = glIsEnabled(GL_FOG);
    cull = glIsEnabled(GL_CULL_FACE);
    alphaTest = glIsEnabled(GL_ALPHA_TEST);
    blending = glIsEnabled(GL_BLEND);
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D);
    glDisable(GL_FOG); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(c[0], c[1], c[2], gain);
    glVertex3f(p[0], p[1], p[2]);
    for (i = 0; i <= 24; ++i) {
        float theta = (float)i * 6.28318530718f / 24.0f;
        float x = cosf(theta) * radius, y = sinf(theta) * radius;
        glColor4f(0,0,0,0);
        glVertex3f(p[0] + m[0]*x + m[1]*y,
                   p[1] + m[4]*x + m[5]*y,
                   p[2] + m[8]*x + m[9]*y);
    }
    glEnd();
    glColor4f(previousColor[0],previousColor[1],previousColor[2],previousColor[3]);
    glDepthMask(depthWrite);
    glBlendFunc(srcBlend, dstBlend);
    if (lighting) glEnable(GL_LIGHTING);
    if (texture) glEnable(GL_TEXTURE_2D);
    if (fog) glEnable(GL_FOG);
    if (cull) glEnable(GL_CULL_FACE);
    if (alphaTest) glEnable(GL_ALPHA_TEST);
    if (!blending) glDisable(GL_BLEND);
}
float catSDLWeaponLightStrength(void) { return gSceneActive ? gWeaponLight : 0; }
float catSDLEnvironmentLightStrength(void) { return gSceneActive ? gEnvironment : 0; }
float catSDLStarLightStrength(void) { return gSceneActive ? gStar : 0; }
float catSDLObjectDetailMultiplier(void) { return gDetail; }
float catSDLRenderDistanceMultiplier(void) { return gDrawDistance; }
int catSDLMenuBilinearEnabled(void) { return gBilinear; }

#else /* Desktop build without shaders: retain the historical no-op path. */
void hwGraphicsReadConfig(void) {}
void hwGraphicsWriteConfig(FILE *file) { (void)file; }
void hwGraphicsShutdown(void) {}
int hwGraphicsAntiAliasing(void) { return 0; }
int hwGraphicsVSync(void) { return 1; }
void catSDLSceneBloom(void) {}
void catSDLSceneHDRBegin(void) {}
void catSDLSceneHDRPromote(void) {}
void catSDLSceneEffectsBegin(float n,float f) { (void)n;(void)f; }
void catSDLSceneDepthCapture(void) {}
void catSDLSoftParticleBegin(void) {}
void catSDLSoftParticleEnd(void) {}
void catSDLTextureSampling(void) {}
void catSDLTextureUpdated(void) {}
void catSDLDrawEngineHalo(const float *p,float r,const float *c,float t) { (void)p;(void)r;(void)c;(void)t; }
float catSDLWeaponLightStrength(void) { return 0; }
float catSDLEnvironmentLightStrength(void) { return 0; }
float catSDLStarLightStrength(void) { return 0; }
float catSDLObjectDetailMultiplier(void) { return 0.5f; }
float catSDLRenderDistanceMultiplier(void) { return 1; }
int catSDLMenuBilinearEnabled(void) { return 0; }
#endif
