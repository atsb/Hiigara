/* Cataclysm presentation effects, adapted to Homeworld's SDL3 renderer. */
#ifndef HW_GRAPHICS_H
#define HW_GRAPHICS_H
#include <stdio.h>
void hwGraphicsReadConfig(void);
void hwGraphicsWriteConfig(FILE *file);
void hwGraphicsShutdown(void);
int hwGraphicsAntiAliasing(void);
int hwGraphicsVSync(void);
void catSDLSceneBloom(void);
void catSDLSceneHDRBegin(void);
void catSDLSceneHDRPromote(void);
void catSDLSceneEffectsBegin(float nearPlane, float farPlane);
void catSDLSceneDepthCapture(void);
void catSDLSoftParticleBegin(void);
void catSDLSoftParticleEnd(void);
void catSDLTextureSampling(void);
void catSDLTextureUpdated(void);
void catSDLDrawEngineHalo(const float *position,float radius,const float *rgb,float throttle);
float catSDLWeaponLightStrength(void);
float catSDLEnvironmentLightStrength(void);
float catSDLStarLightStrength(void);
float catSDLObjectDetailMultiplier(void);
float catSDLRenderDistanceMultiplier(void);
int catSDLMenuBilinearEnabled(void);
#endif
