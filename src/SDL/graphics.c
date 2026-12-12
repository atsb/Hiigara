/* Keep GL loading/shaders independent of legacy engine dispatch symbols. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <stdio.h>
#include <string.h>
#include "graphics.h"
#define catContext SDL_GL_GetCurrentContext()
/* macOS 2.1 compatibility contexts expose framebuffer APIs with EXT suffixes. */
static SDL_FunctionPointer hwGraphicsGetProc(const char *name)
{
    SDL_FunctionPointer fn=SDL_GL_GetProcAddress(name);
    if (!fn && (strstr(name,"Framebuffer") || strstr(name,"Renderbuffer"))) {
        char alias[96];
        snprintf(alias,sizeof(alias),"%sEXT",name);
        fn=SDL_GL_GetProcAddress(alias);
    }
    return fn;
}
#define SDL_GL_GetProcAddress hwGraphicsGetProc
static void catSDLTrace(const char *message) { SDL_Log("Graphics: %s", message); }
#include "graphics/cat_sdl3_graphics.inc"
void hwGraphicsReadConfig(void)
{
    catGraphicsReadConfig();
    SDL_Log("Graphics: AA=%d HDR=%d exposure=%.2f auto=%d bloom=%d strength=%.2f saturation=%.2f overbright=%.2f contrast=%.2f",
        catGraphicsAA,catHDREnabled,catHDRExposure,catHDRAutoExposure,catGraphicsBloom,
        catBloomStrength,catSceneSaturation,catSceneOverbright,catSceneContrast);
}
void hwGraphicsShutdown(void) { catGraphicsShutdown(); }
int hwGraphicsAntiAliasing(void) { return catGraphicsAA; }
int hwGraphicsVSync(void) { return catGraphicsVSync; }
