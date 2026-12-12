#include <SDL3/SDL_opengl_glext.h>
#include <math.h>
#include <stdlib.h>
#include <ctype.h>
#include "File.h"
typedef void (APIENTRY *CatGLGetIntegerv)(GLenum a, GLint *b);
static CatGLGetIntegerv cgGetIntegerv;
typedef void (APIENTRY *CatGLPushAttrib)(GLbitfield a);
static CatGLPushAttrib cgPushAttrib;
typedef void (APIENTRY *CatGLPopAttrib)(void);
static CatGLPopAttrib cgPopAttrib;
typedef void (APIENTRY *CatGLDisable)(GLenum a);
static CatGLDisable cgDisable;
typedef void (APIENTRY *CatGLEnable)(GLenum a);
static CatGLEnable cgEnable;
typedef GLboolean (APIENTRY *CatGLIsEnabled)(GLenum a);
static CatGLIsEnabled cgIsEnabled;
typedef void (APIENTRY *CatGLViewport)(GLint a, GLint b, GLsizei c, GLsizei d);
static CatGLViewport cgViewport;
typedef void (APIENTRY *CatGLScissor)(GLint a, GLint b, GLsizei c, GLsizei d);
static CatGLScissor cgScissor;
typedef void (APIENTRY *CatGLBlendFunc)(GLenum a, GLenum b);
static CatGLBlendFunc cgBlendFunc;
typedef void (APIENTRY *CatGLPolygonMode)(GLenum a, GLenum b);
static CatGLPolygonMode cgPolygonMode;
typedef void (APIENTRY *CatGLBlendEquation)(GLenum a);
static CatGLBlendEquation cgBlendEquation;
typedef void (APIENTRY *CatGLColorMask)(GLboolean a, GLboolean b, GLboolean c, GLboolean d);
static CatGLColorMask cgColorMask;
typedef void (APIENTRY *CatGLBegin)(GLenum a);
static CatGLBegin cgBegin;
typedef void (APIENTRY *CatGLEnd)(void);
static CatGLEnd cgEnd;
typedef void (APIENTRY *CatGLVertex2f)(GLfloat a, GLfloat b);
static CatGLVertex2f cgVertex2f;
typedef void (APIENTRY *CatGLTexCoord2f)(GLfloat a, GLfloat b);
static CatGLTexCoord2f cgTexCoord2f;
typedef void (APIENTRY *CatGLGenTextures)(GLsizei a, GLuint *b);
static CatGLGenTextures cgGenTextures;
typedef void (APIENTRY *CatGLDeleteTextures)(GLsizei a, const GLuint *b);
static CatGLDeleteTextures cgDeleteTextures;
typedef void (APIENTRY *CatGLBindTexture)(GLenum a, GLuint b);
static CatGLBindTexture cgBindTexture;
typedef void (APIENTRY *CatGLTexParameteri)(GLenum a, GLenum b, GLint c);
static CatGLTexParameteri cgTexParameteri;
typedef void (APIENTRY *CatGLTexImage2D)(GLenum a, GLint b, GLint c, GLsizei d, GLsizei e, GLint f, GLenum g, GLenum h, const void *i);
static CatGLTexImage2D cgTexImage2D;
typedef void (APIENTRY *CatGLCopyTexSubImage2D)(GLenum a, GLint b, GLint c, GLint d, GLint e, GLint f, GLsizei g, GLsizei h);
static CatGLCopyTexSubImage2D cgCopyTexSubImage2D;
typedef void (APIENTRY *CatGLActiveTexture)(GLenum a);
static CatGLActiveTexture cgActiveTexture;
typedef GLuint (APIENTRY *CatGLCreateShader)(GLenum a);
static CatGLCreateShader cgCreateShader;
typedef void (APIENTRY *CatGLShaderSource)(GLuint a, GLsizei b, const char *const *c, const GLint *d);
static CatGLShaderSource cgShaderSource;
typedef void (APIENTRY *CatGLCompileShader)(GLuint a);
static CatGLCompileShader cgCompileShader;
typedef void (APIENTRY *CatGLGetShaderiv)(GLuint a, GLenum b, GLint *c);
static CatGLGetShaderiv cgGetShaderiv;
typedef void (APIENTRY *CatGLGetShaderInfoLog)(GLuint a, GLsizei b, GLsizei *c, char *d);
static CatGLGetShaderInfoLog cgGetShaderInfoLog;
typedef void (APIENTRY *CatGLDeleteShader)(GLuint a);
static CatGLDeleteShader cgDeleteShader;
typedef GLuint (APIENTRY *CatGLCreateProgram)(void);
static CatGLCreateProgram cgCreateProgram;
typedef void (APIENTRY *CatGLAttachShader)(GLuint a, GLuint b);
static CatGLAttachShader cgAttachShader;
typedef void (APIENTRY *CatGLLinkProgram)(GLuint a);
static CatGLLinkProgram cgLinkProgram;
typedef void (APIENTRY *CatGLGetProgramiv)(GLuint a, GLenum b, GLint *c);
static CatGLGetProgramiv cgGetProgramiv;
typedef void (APIENTRY *CatGLGetProgramInfoLog)(GLuint a, GLsizei b, GLsizei *c, char *d);
static CatGLGetProgramInfoLog cgGetProgramInfoLog;
typedef void (APIENTRY *CatGLDeleteProgram)(GLuint a);
static CatGLDeleteProgram cgDeleteProgram;
typedef void (APIENTRY *CatGLUseProgram)(GLuint a);
static CatGLUseProgram cgUseProgram;
typedef GLint (APIENTRY *CatGLGetUniformLocation)(GLuint a, const char *b);
static CatGLGetUniformLocation cgGetUniformLocation;
typedef void (APIENTRY *CatGLUniform1i)(GLint a, GLint b);
static CatGLUniform1i cgUniform1i;
typedef void (APIENTRY *CatGLUniform1f)(GLint a, GLfloat b);
static CatGLUniform1f cgUniform1f;
typedef void (APIENTRY *CatGLUniform2f)(GLint a, GLfloat b, GLfloat c);
static CatGLUniform2f cgUniform2f;
typedef void (APIENTRY *CatGLGenFramebuffers)(GLsizei a, GLuint *b);
static CatGLGenFramebuffers cgGenFramebuffers;
typedef void (APIENTRY *CatGLDeleteFramebuffers)(GLsizei a, const GLuint *b);
static CatGLDeleteFramebuffers cgDeleteFramebuffers;
typedef void (APIENTRY *CatGLBindFramebuffer)(GLenum a, GLuint b);
static CatGLBindFramebuffer cgBindFramebuffer;
typedef void (APIENTRY *CatGLFramebufferTexture2D)(GLenum a, GLenum b, GLenum c, GLuint d, GLint e);
static CatGLFramebufferTexture2D cgFramebufferTexture2D;
typedef GLenum (APIENTRY *CatGLCheckFramebufferStatus)(GLenum a);
static CatGLCheckFramebufferStatus cgCheckFramebufferStatus;

/* Homeworld.cfg overrides these defaults. */
static int catGraphicsAA = 4, catGraphicsBloom = 1;
static int catSoftParticles = 1, catEngineHalos = 1, catWeaponLighting = 1, catTextureMipmaps = 1;
static float catSoftParticleDistance = 42.0f, catEngineHaloStrength = 0.30f;
static float catWeaponLightStrength = 0.50f, catTextureAnisotropy = 16.0f;
static float catEnvironmentLightStrength = 0.12f, catStarLightStrength = 0.20f;
static float catBloomKnee = 0.08f, catSceneContrast = 1.10f;
static void catEffectsShutdown(void);
static int catHDRSceneActive;
static void catHDRShutdown(void);
static int catHDRCompose(void);
void catSDLSceneHDRBegin(void);
static void catEffectsEnd(void);
static int catMenuBilinear = 0;
/* Swap at the monitor refresh by default; 0 allows users to opt out. */
static int catGraphicsVSync = 1;
/* Relative to the preceding SDL build: its detail range already equals 2x retail. */
static float catObjectDetailMultiplier = 6.0f, catRenderDistanceMultiplier = 2.0f;
float catSDLObjectDetailMultiplier(void) { return catObjectDetailMultiplier; }
float catSDLRenderDistanceMultiplier(void) { return catRenderDistanceMultiplier; }
static float catBloomStrength = 0.25f, catBloomThreshold = 0.80f;
static float catSceneSaturation = 1.16f, catSceneOverbright = 0.90f;
/* Cinematic HDR runs the legacy 3D scene into a floating-point framebuffer.
 * The menus, HUD, Fleet Intel and movie presentation remain on the default FB. */
static int catHDREnabled = 1, catHDRAutoExposure = 1;
static float catHDRExposure = 0.55f, catHDRAdaptation = 0.85f;
static float catHDREmissive = 1.20f;
static int catBloomReady, catBloomFailed, catBloomW, catBloomH;
static GLuint catBloomProgram, catBloomTextures[3], catBloomFBO;
static GLint catBloomSourceLoc,catBloomModeLoc,catBloomStepLoc,catBloomThresholdLoc,catBloomStrengthLoc;
static GLint catSceneSaturationLoc, catSceneOverbrightLoc, catSceneContrastLoc, catBloomKneeLoc;

int catSDLMenuBilinearEnabled(void)
{
    return catMenuBilinear;
}

/* Enhanced rendering settings are stored exclusively in Homeworld.cfg.
 * Return zero for unrelated original Homeworld graphics keys. */
static int catGraphicsApplySetting(const char *key, double number)
{
    if (!isfinite(number)) return 0;
    if (!SDL_strcasecmp(key, "AntiAliasing")) {
            if (number == 0 || number == 2 || number == 4 || number == 8) catGraphicsAA = (int)number;
            else catSDLTrace("AntiAliasing must be 0, 2, 4 or 8");
        } else if (!SDL_strcasecmp(key, "Bloom")) {
            if (number == 0 || number == 1) catGraphicsBloom = (int)number;
            else catSDLTrace("Bloom must be 0 or 1");
        } else if (!SDL_strcasecmp(key, "HDR")) {
            if(number==0 || number==1)catHDREnabled=(int)number;
            else catSDLTrace("HDR must be 0 or 1");
        } else if (!SDL_strcasecmp(key, "HDRAutoExposure")) {
            if(number==0 || number==1)catHDRAutoExposure=(int)number;
            else catSDLTrace("HDRAutoExposure must be 0 or 1");
        } else if (!SDL_strcasecmp(key, "HDRExposure")) {
            if(number>=0.5 && number<=2.0)catHDRExposure=(float)number;
            else catSDLTrace("HDRExposure must be 0.5..2.0");
        } else if (!SDL_strcasecmp(key, "HDRAdaptation")) {
            if(number>=0.05 && number<=3.0)catHDRAdaptation=(float)number;
            else catSDLTrace("HDRAdaptation must be 0.05..3.0");
        } else if (!SDL_strcasecmp(key, "HDREmissive")) {
            if(number>=1.0 && number<=6.0)catHDREmissive=(float)number;
            else catSDLTrace("HDREmissive must be 1.0..6.0");
        } else if (!SDL_strcasecmp(key, "VSync")) {
            if (number == 0 || number == 1) catGraphicsVSync = (int)number;
            else catSDLTrace("VSync must be 0 or 1");
        } else if (!SDL_strcasecmp(key, "MenuBilinear")) {
            if (number == 0 || number == 1) catMenuBilinear = (int)number;
            else catSDLTrace("MenuBilinear must be 0 or 1");
        } else if (!SDL_strcasecmp(key, "BloomStrength")) {
            if (number >= 0 && number <= 2) catBloomStrength = (float)number;
            else catSDLTrace("BloomStrength must be between 0 and 2");
        } else if (!SDL_strcasecmp(key, "BloomThreshold")) {
            if (number >= 0 && number <= 3) catBloomThreshold = (float)number;
            else catSDLTrace("BloomThreshold must be between 0 and 3");
        } else if (!SDL_strcasecmp(key, "SceneSaturation")) {
            if (number >= 0 && number <= 2) catSceneSaturation = (float)number;
            else catSDLTrace("SceneSaturation must be between 0 and 2");
        } else if (!SDL_strcasecmp(key, "SceneOverbright")) {
            if (number >= 0.5 && number <= 2) catSceneOverbright = (float)number;
            else catSDLTrace("SceneOverbright must be between 0.5 and 2");
        } else if (!SDL_strcasecmp(key, "SoftParticles") || !SDL_strcasecmp(key, "EngineHalos") ||
                   !SDL_strcasecmp(key, "WeaponLighting") || !SDL_strcasecmp(key, "TextureMipmaps")) {
            if (number != 0 && number != 1) { catSDLTrace("effect toggle must be 0 or 1"); return 1; }
            if (!SDL_strcasecmp(key,"SoftParticles")) catSoftParticles=(int)number;
            if (!SDL_strcasecmp(key,"EngineHalos")) catEngineHalos=(int)number;
            if (!SDL_strcasecmp(key,"WeaponLighting")) catWeaponLighting=(int)number;
            if (!SDL_strcasecmp(key,"TextureMipmaps")) catTextureMipmaps=(int)number;
        } else if (!SDL_strcasecmp(key,"SoftParticleDistance")) {
            if(number >= 1 && number <= 200) catSoftParticleDistance=(float)number;
            else catSDLTrace("SoftParticleDistance must be 1..200 world units");
        } else if (!SDL_strcasecmp(key,"EngineHaloStrength")) {
            if(number >= 0 && number <= 0.5) catEngineHaloStrength=(float)number;
            else catSDLTrace("EngineHaloStrength must be 0..0.5");
        } else if (!SDL_strcasecmp(key,"WeaponLightStrength")) {
            if(number >= 0 && number <= 0.5) catWeaponLightStrength=(float)number;
            else catSDLTrace("WeaponLightStrength must be 0..0.5");
        } else if (!SDL_strcasecmp(key,"EnvironmentLightStrength")) {
            if(number >= 0 && number <= 0.3) catEnvironmentLightStrength=(float)number;
            else catSDLTrace("EnvironmentLightStrength must be 0..0.3");
        } else if (!SDL_strcasecmp(key,"StarLightStrength")) {
            if(number >= 0 && number <= 0.5) catStarLightStrength=(float)number;
            else catSDLTrace("StarLightStrength must be 0..0.5");
        } else if (!SDL_strcasecmp(key,"TextureAnisotropy")) {
            if(number >= 1 && number <= 16) catTextureAnisotropy=(float)number;
            else catSDLTrace("TextureAnisotropy must be 1..16 (limited to driver maximum)");
        } else if (!SDL_strcasecmp(key,"BloomSoftKnee")) {
            if(number >= 0.001 && number <= 0.3) catBloomKnee=(float)number;
            else catSDLTrace("BloomSoftKnee must be 0.001..0.3");
        } else if (!SDL_strcasecmp(key,"SceneContrast")) {
            if(number >= 0.5 && number <= 1.5) catSceneContrast=(float)number;
            else catSDLTrace("SceneContrast must be 0.5..1.5 (1 is neutral)");
        } else if (!SDL_strcasecmp(key,"ObjectDetailMultiplier")) {
            if(number >= 0.5 && number <= 6) catObjectDetailMultiplier=(float)number;
            else catSDLTrace("ObjectDetailMultiplier must be 0.5..6 (1 = preceding SDL build)");
        } else if (!SDL_strcasecmp(key,"RenderDistanceMultiplier")) {
            if(number >= 1 && number <= 2) catRenderDistanceMultiplier=(float)number;
            else catSDLTrace("RenderDistanceMultiplier must be 1..2 (rendering only)");
        } else return 0;
    return 1;
}

/* Accept "Key=value" and Homeworld's "Key    value".
 * Ignore section headings and comments, and reject invalid numeric tails. */
static int catGraphicsParseSetting(char *line, char key[80], double *number)
{
    char *p = line, *start, *end;
    size_t count;
    while (isspace((unsigned char)*p)) ++p;
    if (!*p || *p == '#' || *p == ';' || *p == '[' ||
        (p[0] == '/' && p[1] == '/')) return 0;
    start = p;
    while (*p && !isspace((unsigned char)*p) && *p != '=' &&
           *p != ';' && *p != '#') ++p;
    count = (size_t)(p - start);
    if (!count || count >= 80) return 0;
    memcpy(key, start, count);
    key[count] = '\0';
    while (isspace((unsigned char)*p) || *p == '=') ++p;
    if (!*p) return 0;
    *number = strtod(p, &end);
    if (end == p || !isfinite(*number)) return 0;
    while (isspace((unsigned char)*end)) ++end;
    return !*end || *end == ';' || *end == '#' ||
           (end[0] == '/' && end[1] == '/');
}

/* Read only the graphics section of the exact Homeworld.cfg path used by
 * FF_UserSettingsPath. Original Homeworld graphics keys are left untouched. */
static void catGraphicsReadHomeworldFile(void)
{
    char *path = NULL, line[256], key[80];
    double number;
    FILE *file;
    int inGraphics = 0;
    if (SDL_asprintf(&path, "%sHomeworld.cfg", fileUserSettingsPath) < 0) return;
    file = fopen(path, "r");
    SDL_Log("Graphics: config %s (%s)", path, file ? "opened" : "not opened; using defaults");
    SDL_free(path);
    if (!file) return;
    while (fgets(line, sizeof(line), file)) {
        char *p = line;
        while (isspace((unsigned char)*p)) ++p;
        if (*p == '[') {
            char *end = strchr(++p, ']');
            if (end) {
                *end = '\0';
                while (end > p && isspace((unsigned char)end[-1])) *--end = '\0';
                inGraphics = (!SDL_strcasecmp(p, "graphics options") ||
                              !SDL_strcasecmp(p, "graphics"));
            } else inGraphics = 0;
            continue;
        }
        if (inGraphics && catGraphicsParseSetting(line, key, &number))
            (void)catGraphicsApplySetting(key, number);
    }
    fclose(file);
}

static void catGraphicsReadConfig(void)
{
    /* Keep runtime fallbacks identical to the compiled-in visual defaults. */
    catGraphicsAA = 4; catGraphicsBloom = 1;
    catSoftParticles = catEngineHalos = catWeaponLighting = catTextureMipmaps = 1;
    catSoftParticleDistance = 42.0f; catEngineHaloStrength = 0.30f;
    catWeaponLightStrength = 0.50f; catTextureAnisotropy = 16.0f;
    catEnvironmentLightStrength = 0.12f; catStarLightStrength = 0.20f;
    catBloomKnee = 0.08f; catSceneContrast = 1.10f;
    catMenuBilinear = 0; catGraphicsVSync = 1;
    catObjectDetailMultiplier = 6.0f; catRenderDistanceMultiplier = 2.0f;
    catBloomStrength = 0.25f; catBloomThreshold = 0.80f;
    catSceneSaturation = 1.16f; catSceneOverbright = 0.90f;
    catHDREnabled = 1; catHDRAutoExposure = 1;
    catHDRExposure = 0.55f; catHDRAdaptation = 0.85f; catHDREmissive = 1.20f;

    /* Homeworld.cfg is the sole source of persistent enhanced graphics settings.
     * In its absence, the defaults above remain active. */
    catGraphicsReadHomeworldFile();
}

/* Called while utility.c writes [graphics options], before [sound options]. */
void hwGraphicsWriteConfig(FILE *file)
{
    if (!file) return;
    fprintf(file, "\n; Enhanced SDL3 rendering effects\n");
    fprintf(file, "AntiAliasing    %d\n", catGraphicsAA);
    fprintf(file, "Bloom    %d\n", catGraphicsBloom);
    fprintf(file, "HDR    %d\n", catHDREnabled);
    fprintf(file, "HDRAutoExposure    %d\n", catHDRAutoExposure);
    fprintf(file, "HDRExposure    %.9g\n", catHDRExposure);
    fprintf(file, "HDRAdaptation    %.9g\n", catHDRAdaptation);
    fprintf(file, "HDREmissive    %.9g\n", catHDREmissive);
    fprintf(file, "MenuBilinear    %d\n", catMenuBilinear);
    fprintf(file, "VSync    %d\n", catGraphicsVSync);
    fprintf(file, "BloomStrength    %.9g\n", catBloomStrength);
    fprintf(file, "BloomThreshold    %.9g\n", catBloomThreshold);
    fprintf(file, "SceneSaturation    %.9g\n", catSceneSaturation);
    fprintf(file, "SceneOverbright    %.9g\n", catSceneOverbright);
    fprintf(file, "SoftParticles    %d\n", catSoftParticles);
    fprintf(file, "EngineHalos    %d\n", catEngineHalos);
    fprintf(file, "WeaponLighting    %d\n", catWeaponLighting);
    fprintf(file, "TextureMipmaps    %d\n", catTextureMipmaps);
    fprintf(file, "SoftParticleDistance    %.9g\n", catSoftParticleDistance);
    fprintf(file, "EngineHaloStrength    %.9g\n", catEngineHaloStrength);
    fprintf(file, "WeaponLightStrength    %.9g\n", catWeaponLightStrength);
    fprintf(file, "EnvironmentLightStrength    %.9g\n", catEnvironmentLightStrength);
    fprintf(file, "StarLightStrength    %.9g\n", catStarLightStrength);
    fprintf(file, "TextureAnisotropy    %.9g\n", catTextureAnisotropy);
    fprintf(file, "BloomSoftKnee    %.9g\n", catBloomKnee);
    fprintf(file, "SceneContrast    %.9g\n", catSceneContrast);
    fprintf(file, "ObjectDetailMultiplier    %.9g\n", catObjectDetailMultiplier);
    fprintf(file, "RenderDistanceMultiplier    %.9g\n", catRenderDistanceMultiplier);
    fprintf(file, "\n");
}

static void catGraphicsShutdown(void)
{
    catEffectsShutdown();
    catHDRShutdown();
    if (catBloomProgram && cgDeleteProgram) cgDeleteProgram(catBloomProgram);
    if (catBloomFBO && cgDeleteFramebuffers) cgDeleteFramebuffers(1, &catBloomFBO);
    if (catBloomTextures[0] && cgDeleteTextures) cgDeleteTextures(3, catBloomTextures);
    catBloomProgram = catBloomFBO = 0;
    memset(catBloomTextures, 0, sizeof(catBloomTextures));
    catBloomReady = catBloomFailed = catBloomW = catBloomH = 0;
}

static int catGraphicsLoadGL(void)
{
    cgGetIntegerv = (CatGLGetIntegerv)SDL_GL_GetProcAddress("glGetIntegerv");
    if (!cgGetIntegerv) { catSDLTrace("bloom unavailable: glGetIntegerv"); return 0; }
    cgPushAttrib = (CatGLPushAttrib)SDL_GL_GetProcAddress("glPushAttrib");
    if (!cgPushAttrib) { catSDLTrace("bloom unavailable: glPushAttrib"); return 0; }
    cgPopAttrib = (CatGLPopAttrib)SDL_GL_GetProcAddress("glPopAttrib");
    if (!cgPopAttrib) { catSDLTrace("bloom unavailable: glPopAttrib"); return 0; }
    cgDisable = (CatGLDisable)SDL_GL_GetProcAddress("glDisable");
    if (!cgDisable) { catSDLTrace("bloom unavailable: glDisable"); return 0; }
    cgEnable = (CatGLEnable)SDL_GL_GetProcAddress("glEnable");
    if (!cgEnable) { catSDLTrace("bloom unavailable: glEnable"); return 0; }
    cgIsEnabled = (CatGLIsEnabled)SDL_GL_GetProcAddress("glIsEnabled");
    if (!cgIsEnabled) { catSDLTrace("bloom unavailable: glIsEnabled"); return 0; }
    cgViewport = (CatGLViewport)SDL_GL_GetProcAddress("glViewport");
    if (!cgViewport) { catSDLTrace("bloom unavailable: glViewport"); return 0; }
    cgScissor = (CatGLScissor)SDL_GL_GetProcAddress("glScissor");
    if (!cgScissor) { catSDLTrace("bloom unavailable: glScissor"); return 0; }
    cgPolygonMode=(CatGLPolygonMode)SDL_GL_GetProcAddress("glPolygonMode");
    cgBlendEquation=(CatGLBlendEquation)SDL_GL_GetProcAddress("glBlendEquation");
    if(!cgPolygonMode || !cgBlendEquation) return 0;
    cgBlendFunc = (CatGLBlendFunc)SDL_GL_GetProcAddress("glBlendFunc");
    if (!cgBlendFunc) { catSDLTrace("bloom unavailable: glBlendFunc"); return 0; }
    cgColorMask = (CatGLColorMask)SDL_GL_GetProcAddress("glColorMask");
    if (!cgColorMask) { catSDLTrace("bloom unavailable: glColorMask"); return 0; }
    cgBegin = (CatGLBegin)SDL_GL_GetProcAddress("glBegin");
    if (!cgBegin) { catSDLTrace("bloom unavailable: glBegin"); return 0; }
    cgEnd = (CatGLEnd)SDL_GL_GetProcAddress("glEnd");
    if (!cgEnd) { catSDLTrace("bloom unavailable: glEnd"); return 0; }
    cgVertex2f = (CatGLVertex2f)SDL_GL_GetProcAddress("glVertex2f");
    if (!cgVertex2f) { catSDLTrace("bloom unavailable: glVertex2f"); return 0; }
    cgTexCoord2f = (CatGLTexCoord2f)SDL_GL_GetProcAddress("glTexCoord2f");
    if (!cgTexCoord2f) { catSDLTrace("bloom unavailable: glTexCoord2f"); return 0; }
    cgGenTextures = (CatGLGenTextures)SDL_GL_GetProcAddress("glGenTextures");
    if (!cgGenTextures) { catSDLTrace("bloom unavailable: glGenTextures"); return 0; }
    cgDeleteTextures = (CatGLDeleteTextures)SDL_GL_GetProcAddress("glDeleteTextures");
    if (!cgDeleteTextures) { catSDLTrace("bloom unavailable: glDeleteTextures"); return 0; }
    cgBindTexture = (CatGLBindTexture)SDL_GL_GetProcAddress("glBindTexture");
    if (!cgBindTexture) { catSDLTrace("bloom unavailable: glBindTexture"); return 0; }
    cgTexParameteri = (CatGLTexParameteri)SDL_GL_GetProcAddress("glTexParameteri");
    if (!cgTexParameteri) { catSDLTrace("bloom unavailable: glTexParameteri"); return 0; }
    cgTexImage2D = (CatGLTexImage2D)SDL_GL_GetProcAddress("glTexImage2D");
    if (!cgTexImage2D) { catSDLTrace("bloom unavailable: glTexImage2D"); return 0; }
    cgCopyTexSubImage2D = (CatGLCopyTexSubImage2D)SDL_GL_GetProcAddress("glCopyTexSubImage2D");
    if (!cgCopyTexSubImage2D) { catSDLTrace("bloom unavailable: glCopyTexSubImage2D"); return 0; }
    cgActiveTexture = (CatGLActiveTexture)SDL_GL_GetProcAddress("glActiveTexture");
    if (!cgActiveTexture) { catSDLTrace("bloom unavailable: glActiveTexture"); return 0; }
    cgCreateShader = (CatGLCreateShader)SDL_GL_GetProcAddress("glCreateShader");
    if (!cgCreateShader) { catSDLTrace("bloom unavailable: glCreateShader"); return 0; }
    cgShaderSource = (CatGLShaderSource)SDL_GL_GetProcAddress("glShaderSource");
    if (!cgShaderSource) { catSDLTrace("bloom unavailable: glShaderSource"); return 0; }
    cgCompileShader = (CatGLCompileShader)SDL_GL_GetProcAddress("glCompileShader");
    if (!cgCompileShader) { catSDLTrace("bloom unavailable: glCompileShader"); return 0; }
    cgGetShaderiv = (CatGLGetShaderiv)SDL_GL_GetProcAddress("glGetShaderiv");
    if (!cgGetShaderiv) { catSDLTrace("bloom unavailable: glGetShaderiv"); return 0; }
    cgGetShaderInfoLog = (CatGLGetShaderInfoLog)SDL_GL_GetProcAddress("glGetShaderInfoLog");
    if (!cgGetShaderInfoLog) { catSDLTrace("bloom unavailable: glGetShaderInfoLog"); return 0; }
    cgDeleteShader = (CatGLDeleteShader)SDL_GL_GetProcAddress("glDeleteShader");
    if (!cgDeleteShader) { catSDLTrace("bloom unavailable: glDeleteShader"); return 0; }
    cgCreateProgram = (CatGLCreateProgram)SDL_GL_GetProcAddress("glCreateProgram");
    if (!cgCreateProgram) { catSDLTrace("bloom unavailable: glCreateProgram"); return 0; }
    cgAttachShader = (CatGLAttachShader)SDL_GL_GetProcAddress("glAttachShader");
    if (!cgAttachShader) { catSDLTrace("bloom unavailable: glAttachShader"); return 0; }
    cgLinkProgram = (CatGLLinkProgram)SDL_GL_GetProcAddress("glLinkProgram");
    if (!cgLinkProgram) { catSDLTrace("bloom unavailable: glLinkProgram"); return 0; }
    cgGetProgramiv = (CatGLGetProgramiv)SDL_GL_GetProcAddress("glGetProgramiv");
    if (!cgGetProgramiv) { catSDLTrace("bloom unavailable: glGetProgramiv"); return 0; }
    cgGetProgramInfoLog = (CatGLGetProgramInfoLog)SDL_GL_GetProcAddress("glGetProgramInfoLog");
    if (!cgGetProgramInfoLog) { catSDLTrace("bloom unavailable: glGetProgramInfoLog"); return 0; }
    cgDeleteProgram = (CatGLDeleteProgram)SDL_GL_GetProcAddress("glDeleteProgram");
    if (!cgDeleteProgram) { catSDLTrace("bloom unavailable: glDeleteProgram"); return 0; }
    cgUseProgram = (CatGLUseProgram)SDL_GL_GetProcAddress("glUseProgram");
    if (!cgUseProgram) { catSDLTrace("bloom unavailable: glUseProgram"); return 0; }
    cgGetUniformLocation = (CatGLGetUniformLocation)SDL_GL_GetProcAddress("glGetUniformLocation");
    if (!cgGetUniformLocation) { catSDLTrace("bloom unavailable: glGetUniformLocation"); return 0; }
    cgUniform1i = (CatGLUniform1i)SDL_GL_GetProcAddress("glUniform1i");
    if (!cgUniform1i) { catSDLTrace("bloom unavailable: glUniform1i"); return 0; }
    cgUniform1f = (CatGLUniform1f)SDL_GL_GetProcAddress("glUniform1f");
    if (!cgUniform1f) { catSDLTrace("bloom unavailable: glUniform1f"); return 0; }
    cgUniform2f = (CatGLUniform2f)SDL_GL_GetProcAddress("glUniform2f");
    if (!cgUniform2f) { catSDLTrace("bloom unavailable: glUniform2f"); return 0; }
    cgGenFramebuffers = (CatGLGenFramebuffers)SDL_GL_GetProcAddress("glGenFramebuffers");
    if (!cgGenFramebuffers) cgGenFramebuffers = (CatGLGenFramebuffers)SDL_GL_GetProcAddress("glGenFramebuffersEXT");
    if (!cgGenFramebuffers) { catSDLTrace("bloom unavailable: glGenFramebuffers"); return 0; }
    cgDeleteFramebuffers = (CatGLDeleteFramebuffers)SDL_GL_GetProcAddress("glDeleteFramebuffers");
    if (!cgDeleteFramebuffers) cgDeleteFramebuffers = (CatGLDeleteFramebuffers)SDL_GL_GetProcAddress("glDeleteFramebuffersEXT");
    if (!cgDeleteFramebuffers) { catSDLTrace("bloom unavailable: glDeleteFramebuffers"); return 0; }
    cgBindFramebuffer = (CatGLBindFramebuffer)SDL_GL_GetProcAddress("glBindFramebuffer");
    if (!cgBindFramebuffer) cgBindFramebuffer = (CatGLBindFramebuffer)SDL_GL_GetProcAddress("glBindFramebufferEXT");
    if (!cgBindFramebuffer) { catSDLTrace("bloom unavailable: glBindFramebuffer"); return 0; }
    cgFramebufferTexture2D = (CatGLFramebufferTexture2D)SDL_GL_GetProcAddress("glFramebufferTexture2D");
    if (!cgFramebufferTexture2D) cgFramebufferTexture2D = (CatGLFramebufferTexture2D)SDL_GL_GetProcAddress("glFramebufferTexture2DEXT");
    if (!cgFramebufferTexture2D) { catSDLTrace("bloom unavailable: glFramebufferTexture2D"); return 0; }
    cgCheckFramebufferStatus = (CatGLCheckFramebufferStatus)SDL_GL_GetProcAddress("glCheckFramebufferStatus");
    if (!cgCheckFramebufferStatus) cgCheckFramebufferStatus = (CatGLCheckFramebufferStatus)SDL_GL_GetProcAddress("glCheckFramebufferStatusEXT");
    if (!cgCheckFramebufferStatus) { catSDLTrace("bloom unavailable: glCheckFramebufferStatus"); return 0; }
    return 1;
}

static GLuint catBloomCompile(GLenum type, const char *source)
{
    GLint ok;
    char log[1024];
    GLuint shader = cgCreateShader(type);
    if (!shader) { catSDLTrace("bloom shader allocation failed"); return 0; }
    cgShaderSource(shader, 1, &source, NULL);
    cgCompileShader(shader);
    cgGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        cgGetShaderInfoLog(shader, sizeof(log), NULL, log);
        catSDLTrace(log); cgDeleteShader(shader); return 0;
    }
    return shader;
}

static int catBloomInit(void)
{
    static const char *vs = "#version 120\nvoid main(){gl_Position=gl_Vertex;gl_TexCoord[0]=gl_MultiTexCoord0;}";
    static const char *fs =
        "#version 120\nuniform sampler2D source; uniform int mode; uniform vec2 stepSize;"
        "uniform float threshold; uniform float strength;"
        "uniform float saturation; uniform float overbright; uniform float contrast; uniform float knee;"
        "vec3 grade(vec3 c){float l=dot(c,vec3(0.2126,0.7152,0.0722));"
        "c=clamp(mix(vec3(l),c,saturation)*overbright,0.0,1.0);"
        "return clamp((c-0.5)*contrast+0.5,0.0,1.0);}"
        "void main(){vec2 uv=gl_TexCoord[0].xy; vec3 c;"
        "if(mode==0){c=texture2D(source,uv).rgb;float b=max(c.r,max(c.g,c.b));"
        "float soft=clamp(b-threshold+knee,0.0,2.0*knee);soft=soft*soft/(4.0*knee);"
        "c*=max(b-threshold,soft)/max(b,0.0001);}"
        "else if(mode==1){c=texture2D(source,uv).rgb*0.227027;"
        "c+=(texture2D(source,uv+stepSize*1.384615).rgb+texture2D(source,uv-stepSize*1.384615).rgb)*0.316216;"
        "c+=(texture2D(source,uv+stepSize*3.230769).rgb+texture2D(source,uv-stepSize*3.230769).rgb)*0.070270;}"
        "else if(mode==2){c=texture2D(source,uv).rgb*strength;}"
        "else{c=grade(texture2D(source,uv).rgb);}gl_FragColor=vec4(c,0.0);}";
    GLuint vert, frag;
    GLint ok;
    char log[1024];
    if (!catGraphicsLoadGL()) return 0;
    vert = catBloomCompile(GL_VERTEX_SHADER, vs);
    frag = catBloomCompile(GL_FRAGMENT_SHADER, fs);
    if (!vert || !frag) { if (vert) cgDeleteShader(vert); if (frag) cgDeleteShader(frag); return 0; }
    catBloomProgram = cgCreateProgram();
    if (!catBloomProgram) { cgDeleteShader(vert);cgDeleteShader(frag);return 0; }
    cgAttachShader(catBloomProgram, vert); cgAttachShader(catBloomProgram, frag);
    cgLinkProgram(catBloomProgram);
    cgDeleteShader(vert); cgDeleteShader(frag);
    cgGetProgramiv(catBloomProgram, GL_LINK_STATUS, &ok);
    if (!ok) { cgGetProgramInfoLog(catBloomProgram,sizeof(log),NULL,log); catSDLTrace(log); return 0; }
    catBloomSourceLoc=cgGetUniformLocation(catBloomProgram,"source");
    catBloomModeLoc=cgGetUniformLocation(catBloomProgram,"mode");
    catBloomStepLoc=cgGetUniformLocation(catBloomProgram,"stepSize");
    catBloomThresholdLoc=cgGetUniformLocation(catBloomProgram,"threshold");
    catBloomStrengthLoc=cgGetUniformLocation(catBloomProgram,"strength");
    catSceneSaturationLoc=cgGetUniformLocation(catBloomProgram,"saturation");
    catSceneOverbrightLoc=cgGetUniformLocation(catBloomProgram,"overbright");
    catSceneContrastLoc=cgGetUniformLocation(catBloomProgram,"contrast");
    catBloomKneeLoc=cgGetUniformLocation(catBloomProgram,"knee");
    cgGenTextures(3, catBloomTextures); cgGenFramebuffers(1, &catBloomFBO);
    catSDLTrace("scene effects shader ready: colour/overbright and optional quarter-resolution bloom");
    return 1;
}

static void catBloomQuad(void)
{
    cgBegin(GL_QUADS);
    cgTexCoord2f(0,0); cgVertex2f(-1,-1);
    cgTexCoord2f(1,0); cgVertex2f(1,-1);
    cgTexCoord2f(1,1); cgVertex2f(1,1);
    cgTexCoord2f(0,1); cgVertex2f(-1,1);
    cgEnd();
}

/* Called after the scene, before pointers, menus, subtitles and HUD. No CPU readback. */
void catSDLSceneBloom(void)
{
    GLint viewport[4], scissor[4], oldProgram, oldFBO, oldActive, oldTexture;
    GLboolean scissored;
    int i, smallW, smallH;
    int gradeScene = catSceneSaturation != 1.0f || catSceneOverbright != 1.0f || catSceneContrast != 1.0f;
    catEffectsEnd();
    if (catHDRCompose()) return;
    if ((!catGraphicsBloom && !gradeScene) || catBloomFailed || !catContext) return;
    if (!catBloomReady) {
        if (!catBloomInit()) { catGraphicsShutdown(); catBloomFailed=1; catSDLTrace("bloom disabled: graphics setup failed"); return; }
        catBloomReady=1;
    }
    cgGetIntegerv(GL_VIEWPORT,viewport); cgGetIntegerv(GL_SCISSOR_BOX,scissor);
    if (viewport[2] <= 0 || viewport[3] <= 0) return;
    scissored=cgIsEnabled(GL_SCISSOR_TEST);
    cgGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram); cgGetIntegerv(GL_FRAMEBUFFER_BINDING,&oldFBO);
    cgGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
    cgActiveTexture(GL_TEXTURE0); cgGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);
    cgPushAttrib(GL_ALL_ATTRIB_BITS);
    cgDisable(GL_DEPTH_TEST); cgDisable(GL_ALPHA_TEST); cgDisable(GL_BLEND); cgDisable(GL_SCISSOR_TEST);
    cgDisable(GL_CULL_FACE); cgDisable(GL_STENCIL_TEST); cgDisable(GL_FOG);
    cgDisable(GL_POLYGON_SMOOTH);
    for(i=0;i<6;i++) cgDisable(GL_CLIP_PLANE0+i);
    cgColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
    cgPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    smallW=(viewport[2]+3)/4; smallH=(viewport[3]+3)/4;
    if(catBloomW!=viewport[2] || catBloomH!=viewport[3]) {
        for(i=0;i<3;i++) {
            cgBindTexture(GL_TEXTURE_2D,catBloomTextures[i]);
            cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            cgTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,i?smallW:viewport[2],i?smallH:viewport[3],0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
        }
        catBloomW=viewport[2];catBloomH=viewport[3];
    }
    cgBindTexture(GL_TEXTURE_2D,catBloomTextures[0]);
    cgCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],viewport[2],viewport[3]);
    cgUseProgram(catBloomProgram);
    cgUniform1i(catBloomSourceLoc,0);
    cgUniform1f(catBloomThresholdLoc,catBloomThreshold);
    cgUniform1f(catBloomStrengthLoc,catBloomStrength);
    cgUniform1f(catSceneSaturationLoc,catSceneSaturation);
    cgUniform1f(catSceneOverbrightLoc,catSceneOverbright);
    cgUniform1f(catSceneContrastLoc,catSceneContrast);
    cgUniform1f(catBloomKneeLoc,catBloomKnee);
    if (catGraphicsBloom) {
      cgBindFramebuffer(GL_FRAMEBUFFER,catBloomFBO); cgViewport(0,0,smallW,smallH);
      for(i=0;i<3;i++) {
        GLuint destination=catBloomTextures[(i==1)?2:1];
        cgFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,destination,0);
        if(cgCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) {
            catBloomFailed=1; catSDLTrace("bloom disabled: incomplete framebuffer"); break;
        }
        cgBindTexture(GL_TEXTURE_2D,catBloomTextures[i==0?0:(i==1?1:2)]);
        cgUniform1i(catBloomModeLoc,i?1:0);
        cgUniform2f(catBloomStepLoc,i==1?1.0f/smallW:0.0f,i==2?1.0f/smallH:0.0f);
        catBloomQuad();
      }
    }
    cgBindFramebuffer(GL_FRAMEBUFFER,(GLuint)oldFBO);
    cgViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    if(scissored) { cgEnable(GL_SCISSOR_TEST);cgScissor(scissor[0],scissor[1],scissor[2],scissor[3]); }
    if(gradeScene) {
        cgBindTexture(GL_TEXTURE_2D,catBloomTextures[0]);
        cgUniform1i(catBloomModeLoc,3);catBloomQuad();
    }
    if(catGraphicsBloom && !catBloomFailed) {
        cgEnable(GL_BLEND);cgBlendEquation(GL_FUNC_ADD);cgBlendFunc(GL_ONE,GL_ONE);
        cgBindTexture(GL_TEXTURE_2D,catBloomTextures[1]);
        cgUniform1i(catBloomModeLoc,2);catBloomQuad();
    }
    cgUseProgram((GLuint)oldProgram);cgPopAttrib();
    cgBindTexture(GL_TEXTURE_2D,(GLuint)oldTexture);cgActiveTexture((GLenum)oldActive);
}

#include "cat_sdl3_effects.inc"

/* Full HDR scene, exposure and presentation. Intentionally included after
 * the legacy bloom fallback and after cat_sdl3_effects.inc. */
#include "cat_sdl3_hdr.inc"
