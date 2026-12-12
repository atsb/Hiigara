/* Optional visual additions. Included after the graphics bridge definitions.
 * Owns no simulation objects and never keeps a Ship/Effect pointer between frames. */
typedef void (APIENTRY *CatGLGetFloatv)(GLenum, GLfloat *);
typedef void (APIENTRY *CatGLTexParameterf)(GLenum, GLenum, GLfloat);
typedef void (APIENTRY *CatGLGetTexLevelParameteriv)(GLenum, GLint, GLenum, GLint *);
typedef void (APIENTRY *CatGLGetTexParameteriv)(GLenum, GLenum, GLint *);
typedef const GLubyte *(APIENTRY *CatGLGetString)(GLenum);
typedef void (APIENTRY *CatGLGenerateMipmap)(GLenum);
typedef void (APIENTRY *CatGLBufferMode)(GLenum);
typedef void (APIENTRY *CatGLBlitFramebuffer)(GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLbitfield,GLenum);
typedef void (APIENTRY *CatGLVertex3f)(GLfloat,GLfloat,GLfloat);
typedef void (APIENTRY *CatGLColor4f)(GLfloat,GLfloat,GLfloat,GLfloat);
typedef void (APIENTRY *CatGLDepthMask)(GLboolean);
static CatGLGetFloatv ceGetFloatv;
static CatGLTexParameterf ceTexParameterf;
static CatGLGetTexLevelParameteriv ceGetTexLevelParameteriv;
static CatGLGetTexParameteriv ceGetTexParameteriv;
static CatGLGetString ceGetString;
static CatGLGenerateMipmap ceGenerateMipmap;
static CatGLBufferMode ceDrawBuffer, ceReadBuffer;
static CatGLBlitFramebuffer ceBlitFramebuffer;
static CatGLVertex3f ceVertex3f;
static CatGLColor4f ceColor4f;
static CatGLDepthMask ceDepthMask;
static int catEffectsLoaded, catSceneActive, catDepthReady, catSoftBound, catSoftFailed;
static int catSoftFrameUniformsDirty;
static float catHaloCircleX[25],catHaloCircleY[25];
static GLuint catDepthTexture, catDepthFBO, catSoftProgram;
static GLint catDepthW,catDepthH,catDepthViewport[4];
static GLint catSoftNearFarLoc,catSoftOriginLoc,catSoftSizeLoc,catSoftDistanceLoc,catSoftFogLoc;
static GLint catSoftOldProgram,catSoftOldActive,catSoftOldTexture;
static float catNearPlane,catFarPlane,catMaxAnisotropy=1.0f;

static int catEffectsLoad(void)
{
    const char *extensions;
    int i;
    if(catEffectsLoaded) return catEffectsLoaded>0;
    catEffectsLoaded=-1;
    if(!catGraphicsLoadGL()) return 0;
#define CE_LOAD(name,type,glname) name=(type)SDL_GL_GetProcAddress(glname); if(!name) {catSDLTrace("scene effects unavailable: " glname);return 0;}
    CE_LOAD(ceGetFloatv,CatGLGetFloatv,"glGetFloatv");
    CE_LOAD(ceTexParameterf,CatGLTexParameterf,"glTexParameterf");
    CE_LOAD(ceGetTexLevelParameteriv,CatGLGetTexLevelParameteriv,"glGetTexLevelParameteriv");
    CE_LOAD(ceGetTexParameteriv,CatGLGetTexParameteriv,"glGetTexParameteriv");
    CE_LOAD(ceGetString,CatGLGetString,"glGetString");
    CE_LOAD(ceDrawBuffer,CatGLBufferMode,"glDrawBuffer");
    CE_LOAD(ceReadBuffer,CatGLBufferMode,"glReadBuffer");
    CE_LOAD(ceVertex3f,CatGLVertex3f,"glVertex3f");
    CE_LOAD(ceColor4f,CatGLColor4f,"glColor4f");
    CE_LOAD(ceDepthMask,CatGLDepthMask,"glDepthMask");
#undef CE_LOAD
    ceGenerateMipmap=(CatGLGenerateMipmap)SDL_GL_GetProcAddress("glGenerateMipmap");
    if(!ceGenerateMipmap) ceGenerateMipmap=(CatGLGenerateMipmap)SDL_GL_GetProcAddress("glGenerateMipmapEXT");
    ceBlitFramebuffer=(CatGLBlitFramebuffer)SDL_GL_GetProcAddress("glBlitFramebuffer");
    if(!ceBlitFramebuffer) ceBlitFramebuffer=(CatGLBlitFramebuffer)SDL_GL_GetProcAddress("glBlitFramebufferEXT");
    extensions=(const char *)ceGetString(GL_EXTENSIONS);
    if(extensions && (strstr(extensions,"GL_EXT_texture_filter_anisotropic") ||
                      strstr(extensions,"GL_ARB_texture_filter_anisotropic")))
        ceGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT,&catMaxAnisotropy);
    for(i=0;i<=24;i++) {
        catHaloCircleX[i]=(float)cos(i*6.28318530718/24);
        catHaloCircleY[i]=(float)sin(i*6.28318530718/24);
    }
    catEffectsLoaded=1;
    catSDLTrace("scene enhancements ready: depth-aware billboards, engine halos, bounded weapon lighting, mesh filtering");
    return 1;
}

void catSDLSceneEffectsBegin(float nearPlane,float farPlane)
{
    catDepthReady=0;
    catSceneActive=catContext && catEffectsLoad();
    catNearPlane=nearPlane;catFarPlane=farPlane;
}

static void catEffectsEnd(void)
{
    catSDLSoftParticleEnd();
    catSceneActive=catDepthReady=0;
}

float catSDLWeaponLightStrength(void) { return catSceneActive && catWeaponLighting ? catWeaponLightStrength : 0.0f; }

float catSDLEnvironmentLightStrength(void) { return catSceneActive ? catEnvironmentLightStrength : 0.0f; }
float catSDLStarLightStrength(void) { return catSceneActive ? catStarLightStrength : 0.0f; }

static int catSoftInit(void)
{
    static const char *vs="#version 120\nvoid main(){vec4 eye=gl_ModelViewMatrix*gl_Vertex;gl_Position=gl_ProjectionMatrix*eye;"
        "gl_FrontColor=gl_Color;gl_TexCoord[0]=gl_MultiTexCoord0;gl_FogFragCoord=abs(eye.z);}";
    static const char *fs="#version 120\nuniform sampler2D image;uniform sampler2D sceneDepth;"
        "uniform vec2 nearFar;uniform vec2 origin;uniform vec2 size;uniform float fadeDistance;uniform int fogged;"
        "float linearDepth(float d){return (2.0*nearFar.x*nearFar.y)/(nearFar.y+nearFar.x-(2.0*d-1.0)*(nearFar.y-nearFar.x));}"
        "void main(){vec4 c=texture2D(image,gl_TexCoord[0].xy)*gl_Color;"
        "float d=texture2D(sceneDepth,(gl_FragCoord.xy-origin)/size).r;"
        "c.a*=clamp((linearDepth(d)-linearDepth(gl_FragCoord.z))/fadeDistance,0.0,1.0);"
        "if(fogged!=0){float z=gl_FogFragCoord;float f;"
        "if(fogged==1)f=(gl_Fog.end-z)*gl_Fog.scale;"
        "else if(fogged==2)f=exp(-gl_Fog.density*z);else f=exp(-gl_Fog.density*gl_Fog.density*z*z);"
        "c.rgb=mix(gl_Fog.color.rgb,c.rgb,clamp(f,0.0,1.0));}"
        "gl_FragColor=c;}";
    GLuint v=catBloomCompile(GL_VERTEX_SHADER,vs),f=catBloomCompile(GL_FRAGMENT_SHADER,fs);
    GLint ok,oldProgram;char log[1024];
    if(!v || !f) {if(v)cgDeleteShader(v);if(f)cgDeleteShader(f);return 0;}
    catSoftProgram=cgCreateProgram();
    cgAttachShader(catSoftProgram,v);cgAttachShader(catSoftProgram,f);cgLinkProgram(catSoftProgram);
    cgDeleteShader(v);cgDeleteShader(f);cgGetProgramiv(catSoftProgram,GL_LINK_STATUS,&ok);
    if(!ok) {cgGetProgramInfoLog(catSoftProgram,sizeof(log),NULL,log);catSDLTrace(log);return 0;}
    catSoftNearFarLoc=cgGetUniformLocation(catSoftProgram,"nearFar");
    catSoftOriginLoc=cgGetUniformLocation(catSoftProgram,"origin");
    catSoftSizeLoc=cgGetUniformLocation(catSoftProgram,"size");
    catSoftDistanceLoc=cgGetUniformLocation(catSoftProgram,"fadeDistance");
    catSoftFogLoc=cgGetUniformLocation(catSoftProgram,"fogged");
    cgGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);cgUseProgram(catSoftProgram);
    cgUniform1i(cgGetUniformLocation(catSoftProgram,"image"),0);
    cgUniform1i(cgGetUniformLocation(catSoftProgram,"sceneDepth"),1);
    cgUseProgram(oldProgram);
    cgGenTextures(1,&catDepthTexture);cgGenFramebuffers(1,&catDepthFBO);
    catSDLTrace("soft-particle shader ready; depth captured after opaque ships, before sorted effects");
    return 1;
}

void catSDLSceneDepthCapture(void)
{
    GLint oldDraw,oldRead,oldActive,oldTexture,drawBuffer,readBuffer;
    GLenum status;
    if(!catSceneActive || !catSoftParticles || catSoftFailed) return;
    if(!ceBlitFramebuffer) {catSoftFailed=1;catSDLTrace("soft particles unavailable: depth blit not supported");return;}
    if(!catSoftProgram && !catSoftInit()) {catSoftFailed=1;return;}
    cgGetIntegerv(GL_VIEWPORT,catDepthViewport);
    if(catDepthViewport[2]<=0 || catDepthViewport[3]<=0) return;
    cgGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&oldDraw);cgGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&oldRead);
    cgGetIntegerv(GL_DRAW_BUFFER,&drawBuffer);cgGetIntegerv(GL_READ_BUFFER,&readBuffer);
    cgGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);cgActiveTexture(GL_TEXTURE1);
    cgGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);cgBindTexture(GL_TEXTURE_2D,catDepthTexture);
    if(catDepthW!=catDepthViewport[2] || catDepthH!=catDepthViewport[3]) {
        catDepthW=catDepthViewport[2];catDepthH=catDepthViewport[3];
        cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_NONE);
        cgTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,catDepthW,catDepthH,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,NULL);
    }
    cgBindFramebuffer(GL_DRAW_FRAMEBUFFER,catDepthFBO);
    cgFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,catDepthTexture,0);
    ceDrawBuffer(GL_NONE);
    cgBindFramebuffer(GL_READ_FRAMEBUFFER,catDepthFBO);ceReadBuffer(GL_NONE);
    cgBindFramebuffer(GL_READ_FRAMEBUFFER,oldRead);
    status=cgCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER);
    if(status==GL_FRAMEBUFFER_COMPLETE) {
        /* Identical source/destination size: also resolves multisampled default depth. */
        GLboolean scissored=cgIsEnabled(GL_SCISSOR_TEST);
        cgDisable(GL_SCISSOR_TEST);
        ceBlitFramebuffer(catDepthViewport[0],catDepthViewport[1],catDepthViewport[0]+catDepthW,catDepthViewport[1]+catDepthH,
                          0,0,catDepthW,catDepthH,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
        if(scissored)cgEnable(GL_SCISSOR_TEST);
        catDepthReady=1;catSoftFrameUniformsDirty=1;
    } else {catSoftFailed=1;catSDLTrace("soft particles disabled: incomplete depth framebuffer");}
    cgBindFramebuffer(GL_DRAW_FRAMEBUFFER,oldDraw);ceDrawBuffer(drawBuffer);
    cgBindFramebuffer(GL_READ_FRAMEBUFFER,oldRead);ceReadBuffer(readBuffer);
    cgBindTexture(GL_TEXTURE_2D,oldTexture);cgActiveTexture(oldActive);
}

void catSDLSoftParticleBegin(void)
{
    GLint fogMode=0;
    if(!catDepthReady || catSoftBound) return;
    cgGetIntegerv(GL_CURRENT_PROGRAM,&catSoftOldProgram);
    /* Leave any existing specialised shader and texture combiner untouched. */
    if(catSoftOldProgram || !cgIsEnabled(GL_BLEND)) return;
    cgGetIntegerv(GL_ACTIVE_TEXTURE,&catSoftOldActive);cgActiveTexture(GL_TEXTURE1);
    cgGetIntegerv(GL_TEXTURE_BINDING_2D,&catSoftOldTexture);cgBindTexture(GL_TEXTURE_2D,catDepthTexture);
    cgActiveTexture(GL_TEXTURE0);cgUseProgram(catSoftProgram);
    if(catSoftFrameUniformsDirty) {
        cgUniform2f(catSoftNearFarLoc,catNearPlane,catFarPlane);
        cgUniform2f(catSoftOriginLoc,(float)catDepthViewport[0],(float)catDepthViewport[1]);
        cgUniform2f(catSoftSizeLoc,(float)catDepthW,(float)catDepthH);
        cgUniform1f(catSoftDistanceLoc,catSoftParticleDistance);
        catSoftFrameUniformsDirty=0;
    }
    if(cgIsEnabled(GL_FOG)) {
        cgGetIntegerv(GL_FOG_MODE,&fogMode);
        fogMode=fogMode==GL_LINEAR?1:(fogMode==GL_EXP?2:3);
    }
    cgUniform1i(catSoftFogLoc,fogMode);
    catSoftBound=1;
}

void catSDLSoftParticleEnd(void)
{
    if(!catSoftBound) return;
    cgUseProgram(catSoftOldProgram);cgActiveTexture(GL_TEXTURE1);cgBindTexture(GL_TEXTURE_2D,catSoftOldTexture);
    cgActiveTexture(catSoftOldActive);catSoftBound=0;
}

void catSDLTextureSampling(void)
{
    GLint width,height=1,levelWidth,maxLevel;
    if(!catContext || (!catTextureMipmaps && catTextureAnisotropy<=1) || !catEffectsLoad()) return;
    if(catTextureMipmaps && ceGenerateMipmap) {
        ceGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);
        if(width==1)ceGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&height);
        ceGetTexLevelParameteriv(GL_TEXTURE_2D,1,GL_TEXTURE_WIDTH,&levelWidth);
        ceGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,&maxLevel);
        if((width>1 || height>1) && (levelWidth==0 || maxLevel==0)) {
            cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,1000);
            ceGenerateMipmap(GL_TEXTURE_2D);
        }
        cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    }
    if(catMaxAnisotropy>1) ceTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_MAX_ANISOTROPY_EXT,
        catTextureAnisotropy<catMaxAnisotropy?catTextureAnisotropy:catMaxAnisotropy);
}

/* Palette/team-colour refreshes replace level zero on an existing GL name. */
void catSDLTextureUpdated(void)
{
    if(catContext && catTextureMipmaps && catEffectsLoad())
        cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,0);
}

void catSDLDrawEngineHalo(const float *position,float radius,const float *rgb,float throttle)
{
    GLfloat m[16];GLint oldProgram,oldActive;int i;
    float alpha=catEngineHaloStrength*throttle;
    if(!catSceneActive || !catEngineHalos || alpha<=0 || radius<=0) return;
    ceGetFloatv(GL_MODELVIEW_MATRIX,m);cgGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
    cgGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);cgActiveTexture(GL_TEXTURE0);
    cgPushAttrib(GL_ALL_ATTRIB_BITS);cgUseProgram(0);
    cgDisable(GL_LIGHTING);cgDisable(GL_TEXTURE_2D);cgDisable(GL_CULL_FACE);cgDisable(GL_ALPHA_TEST);
    cgEnable(GL_DEPTH_TEST);ceDepthMask(GL_FALSE);cgEnable(GL_BLEND);
    cgBlendEquation(GL_FUNC_ADD);
    if(catHDREnabled && catHDRSceneActive) {
        /* Float framebuffer retains emissive values greater than 1.0.
         * Intensity is intentionally bounded by this one effect, not global
         * exposure or the original material/fog alpha rules. */
        cgBlendFunc(GL_ONE,GL_ONE);
    } else cgBlendFunc(GL_SRC_ALPHA,GL_ONE);
    cgBegin(GL_TRIANGLE_FAN);
    ceColor4f(rgb[0]*(catHDRSceneActive?catHDREmissive*alpha:1.0f),
              rgb[1]*(catHDRSceneActive?catHDREmissive*alpha:1.0f),
              rgb[2]*(catHDRSceneActive?catHDREmissive*alpha:1.0f),alpha);
    ceVertex3f(position[0],position[1],position[2]);
    for(i=0;i<=24;i++) {
        float x=catHaloCircleX[i]*radius,y=catHaloCircleY[i]*radius;
        /* HDR uses GL_ONE,GL_ONE: alpha does NOT attenuate source RGB.
         * A coloured vertex with alpha=0 remains fully luminous and made
         * large solid yellow/orange discs. Premultiply the falloff into
         * RGB as well: the outer edge must contribute exactly zero light.
         * This is also equivalent to the previous alpha-zero edge in the
         * legacy GL_SRC_ALPHA,GL_ONE blend path. */
        ceColor4f(0.0f,0.0f,0.0f,0.0f);
        ceVertex3f(position[0]+m[0]*x+m[1]*y,position[1]+m[4]*x+m[5]*y,position[2]+m[8]*x+m[9]*y);
    }
    cgEnd();cgPopAttrib();cgUseProgram(oldProgram);cgActiveTexture(oldActive);
}

static void catEffectsShutdown(void)
{
    if(catSoftProgram && cgDeleteProgram) cgDeleteProgram(catSoftProgram);
    if(catDepthFBO && cgDeleteFramebuffers) cgDeleteFramebuffers(1,&catDepthFBO);
    if(catDepthTexture && cgDeleteTextures) cgDeleteTextures(1,&catDepthTexture);
    catSoftProgram=catDepthFBO=catDepthTexture=0;
    catDepthW=catDepthH=catEffectsLoaded=catSceneActive=catDepthReady=catSoftBound=catSoftFailed=0;
    catMaxAnisotropy=1.0f;catSoftFrameUniformsDirty=0;
}
