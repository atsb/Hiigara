/*
 * Somtaaw cinematic HDR: HDR10 output is deliberately NOT required.
 * Native 3D capture -> linear RGBA16F -> quarter-resolution bloom -> GPU exposure history
 * -> filmic SDR presentation. Legacy HUD, subtitles and NIS are left alone.
 *
 * Legacy fixed-function models/materials, fog, ship sorting and soft particles
 * remain unmodified. GL clamp is disabled only while drawing to the float FBO.
 * On unsupported hardware this entire path fails closed to legacy rendering.
 */
#ifndef GL_RGBA16F
#define GL_RGBA16F 0x881A
#endif
#ifndef GL_DEPTH24_STENCIL8
#define GL_DEPTH24_STENCIL8 0x88F0
#endif
#ifndef GL_DEPTH_COMPONENT32F
#define GL_DEPTH_COMPONENT32F 0x8CAC
#endif
#ifndef GL_DEPTH32F_STENCIL8
#define GL_DEPTH32F_STENCIL8 0x8CAD
#endif
#ifndef GL_CLAMP_FRAGMENT_COLOR
#define GL_CLAMP_FRAGMENT_COLOR 0x891B
#endif
#ifndef GL_FRAMEBUFFER_SRGB
#define GL_FRAMEBUFFER_SRGB 0x8DB9
#endif
#ifndef GL_MAX_SAMPLES
#define GL_MAX_SAMPLES 0x8D57
#endif

typedef void (APIENTRY *CatGLGenRenderbuffers)(GLsizei,GLuint *);
typedef void (APIENTRY *CatGLDeleteRenderbuffers)(GLsizei,const GLuint *);
typedef void (APIENTRY *CatGLBindRenderbuffer)(GLenum,GLuint);
typedef void (APIENTRY *CatGLRenderbufferStorage)(GLenum,GLenum,GLsizei,GLsizei);
typedef void (APIENTRY *CatGLRenderbufferStorageMS)(GLenum,GLsizei,GLenum,GLsizei,GLsizei);
typedef void (APIENTRY *CatGLFramebufferRenderbuffer)(GLenum,GLenum,GLenum,GLuint);
typedef void (APIENTRY *CatGLClampColor)(GLenum,GLenum);
typedef void (APIENTRY *CatGLUniform3f)(GLint,GLfloat,GLfloat,GLfloat);
/* gldll.h exposes glClear as a legacy engine dispatch variable, NOT a
 * directly callable OpenGL entry point in this SDL-owned context. Calling
 * that symbol from the HDR bridge can jump into executable data (AV exec).
 * Resolve and use the function exported by the current SDL GL context. */
typedef void (APIENTRY *CatGLClear)(GLbitfield);
/* A fixed-function display copy is deliberately independent of the HDR
 * shader. It preserves the retail picture even if the optional glow shader
 * fails on a frame. This works for multisampled SDL default framebuffers,
 * unlike blitting a single-sample texture into a multisample framebuffer. */
typedef void (APIENTRY *CatGLMatrixMode)(GLenum);
typedef void (APIENTRY *CatGLPushMatrix)(void);
typedef void (APIENTRY *CatGLPopMatrix)(void);
typedef void (APIENTRY *CatGLLoadIdentity)(void);
typedef void (APIENTRY *CatGLTexEnvi)(GLenum,GLenum,GLint);

static CatGLGenRenderbuffers chGenRenderbuffers;
static CatGLDeleteRenderbuffers chDeleteRenderbuffers;
static CatGLBindRenderbuffer chBindRenderbuffer;
static CatGLRenderbufferStorage chRenderbufferStorage;
static CatGLRenderbufferStorageMS chRenderbufferStorageMS;
static CatGLFramebufferRenderbuffer chFramebufferRenderbuffer;
static CatGLClampColor chClampColor;
static CatGLUniform3f chUniform3f;
static CatGLClear chClear;
static CatGLMatrixMode chMatrixMode;
static CatGLPushMatrix chPushMatrix;
static CatGLPopMatrix chPopMatrix;
static CatGLLoadIdentity chLoadIdentity;
static CatGLTexEnvi chTexEnvi;

static GLuint chProgram, chFBO, chLDRFBO, chLDRTexture, chBloomFBO, chMSFBO;
static GLuint chTextures[5]; /* 0 scene, 1/2 bloom, 3/4 exposure history */
static GLuint chMeterTexture, chMeterSmallTexture;
static GLuint chDepthRB, chMSDepthRB, chMSColorRB;
static int chAvailable, chFailed, chWidth, chHeight, chSamples, chHistory;
/* The retail scene is composited in RGBA8 first. Only selected emissive
 * lighting is transferred to RGBA16F. This keeps legacy additive nebula and
 * translucent texture blending faithful, instead of letting it run to >1. */
static int chSceneCaptured;
static GLint chNativeSamples;
/* catHDRSceneActive is declared by the graphics bridge before the halo code. */
static int chOldViewport[4], chOldFBO, chOldReadFBO, chOldClamp, chOldDrawBuffer, chOldReadBuffer;
static Uint64 chLastTicks;
static GLint chMode, chSource, chBloom, chHistorySource, chStep, chThreshold, chKnee;
static GLint chBloomStrength, chExposure, chSpeed, chAuto, chGrade;

static const char *chVS =
    "#version 120\nvoid main(){gl_Position=gl_Vertex;gl_TexCoord[0]=gl_MultiTexCoord0;}";
static const char *chFS =
    "#version 120\n"
    "uniform sampler2D source,bloomTex,historyTex;"
    "uniform int mode,automatic;uniform vec2 stepSize;"
    "uniform float threshold,knee,bloomStrength,exposure,speed;"
    "uniform vec3 gradeParams;"
    "vec3 filmic(vec3 x){x=max(vec3(0.0),x);return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0);}"
    "float lum(vec3 c){return dot(c,vec3(0.2126,0.7152,0.0722));}"
    "void main(){vec2 uv=gl_TexCoord[0].xy;vec3 c=vec3(0.0);"
    /* Extract highlights with knee support; values above 1 survive. */
    "if(mode==0){float a=automatic!=0?texture2D(historyTex,vec2(0.5)).r:1.0;"
    "c=max(texture2D(source,uv).rgb,vec3(0.0))*exposure*a;float b=max(c.r,max(c.g,c.b));"
    "float soft=clamp(b-threshold+knee,0.0,2.0*knee);soft=soft*soft/(4.0*max(knee,0.001));"
    "c*=max(b-threshold,soft)/max(b,0.0001);}"
    /* Standard 9 tap separable gaussian (bilinear-optimized). */
    "else if(mode==1){c=texture2D(source,uv).rgb*0.227027;"
    "c+=(texture2D(source,uv+stepSize*1.384615).rgb+texture2D(source,uv-stepSize*1.384615).rgb)*0.316216;"
    "c+=(texture2D(source,uv+stepSize*3.230769).rgb+texture2D(source,uv-stepSize*3.230769).rgb)*0.070270;}"
    /* 32x32 screen-average estimator, mip-like low-cost samples. */
    "else if(mode==2){vec2 d=stepSize;"
    "c=(texture2D(source,uv+vec2(-d.x,-d.y)).rgb+texture2D(source,uv+vec2(d.x,-d.y)).rgb+"
    "texture2D(source,uv+vec2(-d.x,d.y)).rgb+texture2D(source,uv+vec2(d.x,d.y)).rgb)*0.25;"
    "c=vec3(lum(c));}"
    /* 4x4 average from the 32x32 meter into the single-pixel observation. */
    "else if(mode==3){float v=0.0;"
    "for(int j=0;j<4;j++)for(int i=0;i<4;i++)v+=texture2D(source,vec2((float(i)+0.5)/4.0,(float(j)+0.5)/4.0)).r;"
    "c=vec3(v/16.0);}"
    /* Temporal exposure lives entirely on the GPU, no glReadPixels stalls. */
    "else if(mode==4){float l=texture2D(source,vec2(0.5)).r;"
    "float target=clamp(0.18/max(0.02,l),0.5,2.0);"
    "float previous=texture2D(historyTex,vec2(0.5)).r;"
    "c=vec3(mix(previous,target,clamp(speed,0.0,1.0)));}"
    /* Mode 6 decodes the captured display colours once. Apply exposure to
     * the full linear scene, add exposed bloom, then tone-map and encode SDR.
     * This is an SDR output pipeline, not HDR10 display signalling. */
    "else if(mode==5){vec3 original=max(texture2D(source,uv).rgb,vec3(0.0));"
    "vec3 b=max(texture2D(bloomTex,uv).rgb,vec3(0.0));"
    "float autoValue=automatic!=0?texture2D(historyTex,vec2(0.5)).r:1.0;"
    "c=filmic(original*exposure*autoValue+b*bloomStrength);"
    "c=pow(c,vec3(1.0/2.2));"
    "float y=lum(c);c=mix(vec3(y),c,gradeParams.x);"
    "c=(c-0.5)*gradeParams.z+0.5;c=clamp(c*gradeParams.y,0.0,1.0);"
    /* Present the complete graded scene. Saturation and contrast require
     * negative as well as positive channel changes relative to retail. */
    "}"
    /* Decode gamma-encoded retail capture before linear HDR processing. */
    "else if(mode==6){c=pow(max(texture2D(source,uv).rgb,vec3(0.0)),vec3(2.2));}"
    "gl_FragColor=vec4(c,1.0);}";

static void *chProc(const char *name,const char *ext)
{
    void *ptr=SDL_GL_GetProcAddress(name);
    if(!ptr && ext)ptr=SDL_GL_GetProcAddress(ext);
    return ptr;
}

static void chReleaseBuffers(void)
{
    if(chFBO && cgDeleteFramebuffers)cgDeleteFramebuffers(1,&chFBO);
    if(chLDRFBO && cgDeleteFramebuffers)cgDeleteFramebuffers(1,&chLDRFBO);
    if(chBloomFBO && cgDeleteFramebuffers)cgDeleteFramebuffers(1,&chBloomFBO);
    if(chMSFBO && cgDeleteFramebuffers)cgDeleteFramebuffers(1,&chMSFBO);
    if(chDepthRB && chDeleteRenderbuffers)chDeleteRenderbuffers(1,&chDepthRB);
    if(chMSDepthRB && chDeleteRenderbuffers)chDeleteRenderbuffers(1,&chMSDepthRB);
    if(chMSColorRB && chDeleteRenderbuffers)chDeleteRenderbuffers(1,&chMSColorRB);
    if(chTextures[0] && cgDeleteTextures)cgDeleteTextures(5,chTextures);
    if(chLDRTexture && cgDeleteTextures)cgDeleteTextures(1,&chLDRTexture);
    if(chMeterTexture && cgDeleteTextures)cgDeleteTextures(1,&chMeterTexture);
    if(chMeterSmallTexture && cgDeleteTextures)cgDeleteTextures(1,&chMeterSmallTexture);
    memset(chTextures,0,sizeof(chTextures));
    chFBO=chLDRFBO=chBloomFBO=chMSFBO=chLDRTexture=0;
    chSceneCaptured=catHDRSceneActive=0;
    chDepthRB=chMSDepthRB=chMSColorRB=chMeterTexture=chMeterSmallTexture=0;
    chWidth=chHeight=chSamples=chHistory=0;
}
static void catHDRShutdown(void)
{
    catHDRSceneActive=0;
    chReleaseBuffers();
    if(chProgram && cgDeleteProgram)cgDeleteProgram(chProgram);
    chProgram=chAvailable=chFailed=0;chLastTicks=0;
}
static int chInit(void)
{
    GLuint vert=0,frag=0;
    GLint ok=0;
    char log[1024];
    if(!catGraphicsLoadGL())return 0;
    chGenRenderbuffers=(CatGLGenRenderbuffers)chProc("glGenRenderbuffers","glGenRenderbuffersEXT");
    chDeleteRenderbuffers=(CatGLDeleteRenderbuffers)chProc("glDeleteRenderbuffers","glDeleteRenderbuffersEXT");
    chBindRenderbuffer=(CatGLBindRenderbuffer)chProc("glBindRenderbuffer","glBindRenderbufferEXT");
    chRenderbufferStorage=(CatGLRenderbufferStorage)chProc("glRenderbufferStorage","glRenderbufferStorageEXT");
    chRenderbufferStorageMS=(CatGLRenderbufferStorageMS)chProc("glRenderbufferStorageMultisample","glRenderbufferStorageMultisampleEXT");
    chFramebufferRenderbuffer=(CatGLFramebufferRenderbuffer)chProc("glFramebufferRenderbuffer","glFramebufferRenderbufferEXT");
    chClampColor=(CatGLClampColor)chProc("glClampColor","glClampColorARB");
    chUniform3f=(CatGLUniform3f)chProc("glUniform3f",NULL);
    chClear=(CatGLClear)chProc("glClear",NULL);
    chMatrixMode=(CatGLMatrixMode)chProc("glMatrixMode",NULL);
    chPushMatrix=(CatGLPushMatrix)chProc("glPushMatrix",NULL);
    chPopMatrix=(CatGLPopMatrix)chProc("glPopMatrix",NULL);
    chLoadIdentity=(CatGLLoadIdentity)chProc("glLoadIdentity",NULL);
    chTexEnvi=(CatGLTexEnvi)chProc("glTexEnvi",NULL);
    if(!chGenRenderbuffers || !chDeleteRenderbuffers || !chBindRenderbuffer ||
       !chRenderbufferStorage || !chFramebufferRenderbuffer || !chClampColor ||
       !chUniform3f || !chClear || !ceBlitFramebuffer || !ceDrawBuffer || !ceReadBuffer ||
       !chMatrixMode || !chPushMatrix || !chPopMatrix || !chLoadIdentity || !chTexEnvi) {
        catSDLTrace("HDR fallback: required SDL OpenGL entry point unavailable (including glClear)");
        return 0;
    }
    vert=catBloomCompile(GL_VERTEX_SHADER,chVS);
    frag=catBloomCompile(GL_FRAGMENT_SHADER,chFS);
    if(!vert || !frag)goto fail;
    chProgram=cgCreateProgram();if(!chProgram)goto fail;
    cgAttachShader(chProgram,vert);cgAttachShader(chProgram,frag);
    cgLinkProgram(chProgram);cgGetProgramiv(chProgram,GL_LINK_STATUS,&ok);
    if(!ok){cgGetProgramInfoLog(chProgram,sizeof(log),NULL,log);catSDLTrace(log);goto fail;}
    cgDeleteShader(vert);cgDeleteShader(frag);
    chMode=cgGetUniformLocation(chProgram,"mode");
    chSource=cgGetUniformLocation(chProgram,"source");
    chBloom=cgGetUniformLocation(chProgram,"bloomTex");
    chHistorySource=cgGetUniformLocation(chProgram,"historyTex");
    chStep=cgGetUniformLocation(chProgram,"stepSize");
    chThreshold=cgGetUniformLocation(chProgram,"threshold");
    chKnee=cgGetUniformLocation(chProgram,"knee");
    chBloomStrength=cgGetUniformLocation(chProgram,"bloomStrength");
    chExposure=cgGetUniformLocation(chProgram,"exposure");
    chSpeed=cgGetUniformLocation(chProgram,"speed");
    chAuto=cgGetUniformLocation(chProgram,"automatic");
    chGrade=cgGetUniformLocation(chProgram,"gradeParams");
    chAvailable=1;
    catSDLTrace("HDR ready: RGBA16F scene, quarter-res float bloom, GPU adaptive exposure, filmic SDR output");
    return 1;
fail:
    if(vert)cgDeleteShader(vert);if(frag)cgDeleteShader(frag);
    if(chProgram)cgDeleteProgram(chProgram);chProgram=0;
    return 0;
}
static void chTexture(GLuint id,int w,int h)
{
    cgBindTexture(GL_TEXTURE_2D,id);
    cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    cgTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,w,h,0,GL_RGBA,GL_FLOAT,NULL);
}
/* The retail scene needs 8-bit attachment blending. In floating point,
 * repeated additive nebula layers accumulate with no 1.0 framebuffer clamp. */
static void chLDRTextureAllocate(GLuint id,int w,int h)
{
    cgBindTexture(GL_TEXTURE_2D,id);
    cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    cgTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    cgTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
}
static int chAttach(GLuint fbo,GLuint texture)
{
    cgBindFramebuffer(GL_FRAMEBUFFER,fbo);
    cgFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
    ceDrawBuffer(GL_COLOR_ATTACHMENT0);
    return cgCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
}
static int chAllocate(int width,int height)
{
    GLint maxSamples=1, oldRB=0, depthBits=0, stencilBits=0;
    GLenum depthFormat;
    int i, quarterW=(width+3)/4,quarterH=(height+3)/4, wanted;
    static const GLfloat one[4]={1,1,1,1};
    if(width<=0 || height<=0 || width>16384 || height>16384)return 0;
    /* Depth blits require identical formats. GLX often supplies depth-only
     * D24 while WGL/macOS can select packed depth/stencil formats. */
    cgGetIntegerv(GL_DEPTH_BITS,&depthBits);
    cgGetIntegerv(GL_STENCIL_BITS,&stencilBits);
    depthFormat = stencilBits ? (depthBits>24 ? GL_DEPTH32F_STENCIL8 : GL_DEPTH24_STENCIL8)
        : (depthBits<=16 ? GL_DEPTH_COMPONENT16 : depthBits<=24 ? GL_DEPTH_COMPONENT24 : GL_DEPTH_COMPONENT32F);
    chReleaseBuffers();
    cgGetIntegerv(GL_RENDERBUFFER_BINDING,&oldRB);
    cgGenTextures(5,chTextures);
    cgGenTextures(1,&chLDRTexture);
    cgGenTextures(1,&chMeterTexture);
    cgGenTextures(1,&chMeterSmallTexture);
    cgGenFramebuffers(1,&chFBO);cgGenFramebuffers(1,&chBloomFBO);
    cgGenFramebuffers(1,&chLDRFBO);
    chTexture(chTextures[0],width,height);
    chLDRTextureAllocate(chLDRTexture,width,height);
    chTexture(chTextures[1],quarterW,quarterH);
    chTexture(chTextures[2],quarterW,quarterH);
    chTexture(chMeterTexture,32,32);
    chTexture(chMeterSmallTexture,1,1);
    for(i=3;i<5;i++){
        chTexture(chTextures[i],1,1);
        cgTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,1,1,0,GL_RGBA,GL_FLOAT,one);
    }
    chGenRenderbuffers(1,&chDepthRB);
    chBindRenderbuffer(GL_RENDERBUFFER,chDepthRB);
    chRenderbufferStorage(GL_RENDERBUFFER,depthFormat,width,height);
    cgBindFramebuffer(GL_FRAMEBUFFER,chFBO);
    cgFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,chTextures[0],0);
    chFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,chDepthRB);
    if(stencilBits)chFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_STENCIL_ATTACHMENT,GL_RENDERBUFFER,chDepthRB);
    ceDrawBuffer(GL_COLOR_ATTACHMENT0);
    if(cgCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)goto fail;
    cgBindFramebuffer(GL_FRAMEBUFFER,chLDRFBO);
    cgFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,chLDRTexture,0);
    chFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,chDepthRB);
    if(stencilBits)chFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_STENCIL_ATTACHMENT,GL_RENDERBUFFER,chDepthRB);
    ceDrawBuffer(GL_COLOR_ATTACHMENT0);
    if(cgCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)goto fail;
    if(!chAttach(chBloomFBO,chTextures[1]))goto fail;
    wanted=catGraphicsAA;
    if(chRenderbufferStorageMS && wanted>=2){
        cgGetIntegerv(GL_MAX_SAMPLES,&maxSamples);
        if(wanted>maxSamples)wanted=maxSamples;
        if(wanted>=2){
            chGenRenderbuffers(1,&chMSColorRB);
            chGenRenderbuffers(1,&chMSDepthRB);
            cgGenFramebuffers(1,&chMSFBO);
            chBindRenderbuffer(GL_RENDERBUFFER,chMSColorRB);
            chRenderbufferStorageMS(GL_RENDERBUFFER,wanted,GL_RGBA8,width,height);
            chBindRenderbuffer(GL_RENDERBUFFER,chMSDepthRB);
            chRenderbufferStorageMS(GL_RENDERBUFFER,wanted,depthFormat,width,height);
            cgBindFramebuffer(GL_FRAMEBUFFER,chMSFBO);
            chFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,chMSColorRB);
            chFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,chMSDepthRB);
            if(stencilBits)chFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_STENCIL_ATTACHMENT,GL_RENDERBUFFER,chMSDepthRB);
            ceDrawBuffer(GL_COLOR_ATTACHMENT0);
            if(cgCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE)chSamples=wanted;
            else {
                cgDeleteFramebuffers(1,&chMSFBO);chMSFBO=0;
                chDeleteRenderbuffers(1,&chMSColorRB);chMSColorRB=0;
                chDeleteRenderbuffers(1,&chMSDepthRB);chMSDepthRB=0;
                catSDLTrace("HDR MSAA unsupported: using single-sample float scene");
            }
        }
    }
    chBindRenderbuffer(GL_RENDERBUFFER,(GLuint)oldRB);
    chWidth=width;chHeight=height;
    return 1;
fail:
    catSDLTrace("HDR fallback: floating-point scene framebuffer incomplete");
    chBindRenderbuffer(GL_RENDERBUFFER,(GLuint)oldRB);
    chReleaseBuffers();
    return 0;
}

/* Native-first presentation: do not redirect the game's main 3D scene
 * away from the SDL backbuffer. Earlier versions depended on capturing an
 * offscreen render, then redrawing it with a fullscreen quad; if either
 * capture or the quad failed on Intel/WGL, SDL swapped a completely black
 * backbuffer. Retail geometry, nebulae, fog and ship materials now always
 * render directly to the normal backbuffer before HDR is attempted. */
void catSDLSceneHDRBegin(void)
{
    GLint viewport[4],oldFbo,oldActive,oldTexture;
    if(!catHDREnabled || !catContext || chFailed || chSceneCaptured)return;
    if(!chAvailable && !chInit()){chFailed=1;return;}
    cgGetIntegerv(GL_VIEWPORT,viewport);
    if(viewport[2]<=0 || viewport[3]<=0)return;
    cgGetIntegerv(GL_FRAMEBUFFER_BINDING,&oldFbo);
    cgGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&chOldReadFBO);
    cgGetIntegerv(GL_READ_BUFFER,&chOldReadBuffer);
    cgGetIntegerv(GL_DRAW_BUFFER,&chOldDrawBuffer);
    cgGetIntegerv(GL_SAMPLES,&chNativeSamples);
    cgGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
    cgActiveTexture(GL_TEXTURE0);cgGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);
    if(chWidth!=viewport[2] || chHeight!=viewport[3]){
        if(!chAllocate(viewport[2],viewport[3])){
            cgBindFramebuffer(GL_DRAW_FRAMEBUFFER,(GLuint)oldFbo);
            cgBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)chOldReadFBO);
            ceDrawBuffer((GLenum)chOldDrawBuffer);
            ceReadBuffer((GLenum)chOldReadBuffer);
            cgBindTexture(GL_TEXTURE_2D,(GLuint)oldTexture);
            cgActiveTexture((GLenum)oldActive);
            chFailed=1;return;
        }
    }
    memcpy(chOldViewport,viewport,sizeof(chOldViewport));
    chOldFBO=oldFbo;
    cgGetIntegerv(GL_CLAMP_FRAGMENT_COLOR,&chOldClamp);
    /* chAllocate creates offscreen FBOs; always restore BOTH native bindings
     * and the draw/read buffer selectors before the retail scene renders. */
    cgBindFramebuffer(GL_DRAW_FRAMEBUFFER,(GLuint)chOldFBO);
    cgBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)chOldReadFBO);
    ceDrawBuffer((GLenum)chOldDrawBuffer);
    ceReadBuffer((GLenum)chOldReadBuffer);
    cgViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    cgBindTexture(GL_TEXTURE_2D,(GLuint)oldTexture);
    cgActiveTexture((GLenum)oldActive);
    chSceneCaptured=1;
}

/* Decode the visible native scene into the linear HDR target, then draw
 * emissive lighting before exposure, bloom and final SDR tone mapping. */
void catSDLSceneHDRPromote(void)
{
    GLint oldProgram,oldActive,oldTexture,oldViewport[4];
    int useMultisample;
    if(!chSceneCaptured || catHDRSceneActive)return;
    cgGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
    cgGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
    cgActiveTexture(GL_TEXTURE0);
    cgGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);
    cgGetIntegerv(GL_VIEWPORT,oldViewport);
    cgPushAttrib(GL_ALL_ATTRIB_BITS);
    cgDisable(GL_SCISSOR_TEST);
    /* A same-sample intermediate preserves the native depth buffer for
     * lighting occlusion. If sample counts differ, resolve colour only and
     * leave the HDR depth buffer cleared (rather than issuing an invalid
     * multisample depth blit). */
    useMultisample=(chNativeSamples>1 && chSamples==chNativeSamples && chMSFBO!=0);
    cgBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)chOldFBO);
    ceReadBuffer((GLenum)chOldDrawBuffer);
    cgBindFramebuffer(GL_DRAW_FRAMEBUFFER,useMultisample?chMSFBO:chLDRFBO);
    ceDrawBuffer(GL_COLOR_ATTACHMENT0);
    ceBlitFramebuffer(chOldViewport[0],chOldViewport[1],
        chOldViewport[0]+chWidth,chOldViewport[1]+chHeight,
        0,0,chWidth,chHeight,
        GL_COLOR_BUFFER_BIT|((useMultisample || chNativeSamples<=1)?GL_DEPTH_BUFFER_BIT:0),
        GL_NEAREST);
    if(useMultisample){
        cgBindFramebuffer(GL_READ_FRAMEBUFFER,chMSFBO);
        ceReadBuffer(GL_COLOR_ATTACHMENT0);
        cgBindFramebuffer(GL_DRAW_FRAMEBUFFER,chLDRFBO);
        ceDrawBuffer(GL_COLOR_ATTACHMENT0);
        ceBlitFramebuffer(0,0,chWidth,chHeight,0,0,chWidth,chHeight,
                          GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT,GL_NEAREST);
    }
    cgBindFramebuffer(GL_FRAMEBUFFER,chFBO);
    ceDrawBuffer(GL_COLOR_ATTACHMENT0);
    cgViewport(0,0,chWidth,chHeight);
    cgDisable(GL_DEPTH_TEST);cgDisable(GL_STENCIL_TEST);
    cgDisable(GL_ALPHA_TEST);cgDisable(GL_BLEND);cgDisable(GL_LIGHTING);
    cgDisable(GL_FOG);cgDisable(GL_CULL_FACE);cgDisable(GL_FRAMEBUFFER_SRGB);
    cgColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    cgUseProgram(chProgram);
    cgUniform1i(chSource,0);cgUniform1i(chMode,6);
    cgBindTexture(GL_TEXTURE_2D,chLDRTexture);
    catBloomQuad();
    cgBindTexture(GL_TEXTURE_2D,(GLuint)oldTexture);
    cgUseProgram((GLuint)oldProgram);
    /* glPopAttrib restores draw/read buffer enums. Bind the framebuffer
     * whose buffer state was pushed before restoring GL_BACK on Mesa/macOS. */
    cgBindFramebuffer(GL_DRAW_FRAMEBUFFER,(GLuint)chOldFBO);
    cgBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)chOldReadFBO);
    cgPopAttrib();
    cgViewport(oldViewport[0],oldViewport[1],oldViewport[2],oldViewport[3]);
    cgActiveTexture((GLenum)oldActive);
    cgBindFramebuffer(GL_FRAMEBUFFER,chFBO);
    ceDrawBuffer(GL_COLOR_ATTACHMENT0);
    chClampColor(GL_CLAMP_FRAGMENT_COLOR,GL_FALSE);
    catHDRSceneActive=1;
}
static void chSourceTexture(int unit,GLuint texture)
{
    cgActiveTexture(GL_TEXTURE0+unit);
    cgBindTexture(GL_TEXTURE_2D,texture);
}
static void chDraw(GLuint fbo,GLuint target,int width,int height,
                   int mode,GLuint source,int sourceW,int sourceH,int horizontal)
{
    cgBindFramebuffer(GL_FRAMEBUFFER,fbo);
    cgFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,target,0);
    ceDrawBuffer(GL_COLOR_ATTACHMENT0);
    cgViewport(0,0,width,height);
    chSourceTexture(0,source);
    cgUniform1i(chMode,mode);
    cgUniform2f(chStep,
        (mode==2 || horizontal)?1.0f/sourceW:0.0f,
        (mode==2 || !horizontal)?1.0f/sourceH:0.0f);
    catBloomQuad();
}
/* The native scene remains the fallback when HDR initialization fails.
 * After successful capture, present the complete graded HDR composite. */
/* Return 1 if scene was handled; 0 hands control to the legacy bloom path. */
static int catHDRCompose(void)
{
    GLint oldProgram,oldActive,oldTexture[3];
    Uint64 now;
    float dt,blend;
    int i,bloomW,bloomH;
    if(!chSceneCaptured)return 0;
    if(!catHDRSceneActive)catSDLSceneHDRPromote();
    chSceneCaptured=catHDRSceneActive=0;
    chClampColor(GL_CLAMP_FRAGMENT_COLOR,(GLenum)chOldClamp);
    cgGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
    cgGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
    for(i=0;i<3;i++){cgActiveTexture(GL_TEXTURE0+i);cgGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture[i]);}
    cgPushAttrib(GL_ALL_ATTRIB_BITS);
    cgDisable(GL_DEPTH_TEST);cgDisable(GL_ALPHA_TEST);cgDisable(GL_BLEND);
    cgDisable(GL_FOG);cgDisable(GL_SCISSOR_TEST);cgDisable(GL_STENCIL_TEST);
    cgDisable(GL_CULL_FACE);cgDisable(GL_LIGHTING);cgDisable(GL_FRAMEBUFFER_SRGB);
    cgDisable(GL_POLYGON_SMOOTH);
    for(i=0;i<6;i++)cgDisable(GL_CLIP_PLANE0+i);
    cgColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    cgPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    cgUseProgram(chProgram);
    cgUniform1i(chSource,0);cgUniform1i(chBloom,1);cgUniform1i(chHistorySource,2);
    /* Threshold is measured in exposed linear light. Bright scene pixels
     * and emissive lighting can contribute; dark backgrounds remain dark. */
    cgUniform1f(chThreshold,catBloomThreshold);
    cgUniform1f(chKnee,catBloomKnee);
    cgUniform1f(chBloomStrength,catBloomStrength);
    cgUniform1f(chExposure,catHDRExposure);
    cgUniform1i(chAuto,catHDRAutoExposure);
    chUniform3f(chGrade,catSceneSaturation,catSceneOverbright,catSceneContrast);
    bloomW=(chWidth+3)/4;bloomH=(chHeight+3)/4;
    if(catHDRAutoExposure){
        chDraw(chBloomFBO,chMeterTexture,32,32,2,chTextures[0],chWidth,chHeight,1);
        chDraw(chBloomFBO,chMeterSmallTexture,1,1,3,chMeterTexture,32,32,1);
        now=SDL_GetTicks();
        dt=chLastTicks?(float)((double)(now-chLastTicks)*0.001):1.0f/60.0f;
        chLastTicks=now;
        if(dt>0.10f)dt=0.10f;
        blend=1.0f-expf(-dt*catHDRAdaptation);
        cgUniform1f(chSpeed,blend);
        chSourceTexture(2,chTextures[3+chHistory]);
        chDraw(chBloomFBO,chTextures[3+(chHistory^1)],1,1,4,chMeterSmallTexture,1,1,1);
        chHistory^=1;
    }
    chSourceTexture(2,chTextures[3+chHistory]);
    if(catGraphicsBloom){
        chDraw(chBloomFBO,chTextures[1],bloomW,bloomH,0,chTextures[0],chWidth,chHeight,1);
        chDraw(chBloomFBO,chTextures[2],bloomW,bloomH,1,chTextures[1],bloomW,bloomH,1);
        chDraw(chBloomFBO,chTextures[1],bloomW,bloomH,1,chTextures[2],bloomW,bloomH,0);
    }
    cgBindFramebuffer(GL_FRAMEBUFFER,(GLuint)chOldFBO);
    ceDrawBuffer((GLenum)chOldDrawBuffer);
    cgViewport(chOldViewport[0],chOldViewport[1],chOldViewport[2],chOldViewport[3]);
    /* Replace RGB with the complete composite. Additive-only presentation
     * clipped every darkening adjustment, defeating saturation/contrast.
     * Preserve alpha; HUD and subtitles are still rendered afterwards. */
    cgUseProgram(chProgram);
    cgDisable(GL_BLEND);
    cgColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
    chSourceTexture(0,chTextures[0]);
    chSourceTexture(1,catGraphicsBloom?chTextures[1]:chTextures[0]);
    chSourceTexture(2,chTextures[3+chHistory]);
    cgActiveTexture(GL_TEXTURE0);
    cgUniform1i(chMode,5);
    if(!catGraphicsBloom)cgUniform1f(chBloomStrength,0.0f);
    catBloomQuad();
    cgUseProgram((GLuint)oldProgram);
    /* The pushed draw/read enums belong to the HDR framebuffer. */
    cgBindFramebuffer(GL_FRAMEBUFFER,chFBO);
    cgPopAttrib();
    /* Restore the *pre-scene* buffers, not the offscreen scene FBO.
     * Otherwise HUD, subtitles and subsequent UI draw invisibly to HDR. */
    cgBindFramebuffer(GL_DRAW_FRAMEBUFFER,(GLuint)chOldFBO);
    cgBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)chOldReadFBO);
    ceDrawBuffer((GLenum)chOldDrawBuffer);
    ceReadBuffer((GLenum)chOldReadBuffer);
    for(i=0;i<3;i++){cgActiveTexture(GL_TEXTURE0+i);cgBindTexture(GL_TEXTURE_2D,(GLuint)oldTexture[i]);}
    cgActiveTexture((GLenum)oldActive);
    return 1;
}
