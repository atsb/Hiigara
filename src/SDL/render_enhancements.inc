/* Deliberate, configurable presentation additions. No saved state or gameplay writes.
 * Four strongest visible sources per frame bound per-ship lighting work. */
typedef struct {
    vector position;
    real32 rgb[3],radius,strength,score;
} cataVisualLight;
static cataVisualLight cataVisualLights[4];
static sdword cataVisualLightCount;

static bool32 cataVisualIsDeathEffect(etgeffectstatic *effect)
{
    sdword race,shipclass,type,level;
    for(race=0;race<NUM_RACES;race++)for(shipclass=0;shipclass<NUM_CLASSES;shipclass++)
        for(type=0;type<EDT_NumberExplosionTypes;type++) {
            etglod *lod=etgDeathEventTable[race][shipclass][type];
            if(lod)for(level=0;level<lod->nLevels;level++)if(lod->level[level]==effect)return TRUE;
        }
    for(type=0;type<NUM_DERELICTTYPES;type++)for(shipclass=0;shipclass<EDT_NumberExplosionTypes;shipclass++) {
        etglod *lod=etgDeathEventTableDerelict[type][shipclass];
        if(lod)for(level=0;level<lod->nLevels;level++)if(lod->level[level]==effect)return TRUE;
    }
    return FALSE;
}

static void cataVisualLightAdd(Camera *camera,vector position,color rgb,real32 radius,real32 strength)
{
    vector delta;
    sdword i,index=cataVisualLightCount;
    real32 score;
    vecSub(delta,position,camera->eyeposition);
    score=strength*radius*radius/(vecMagnitudeSquared(delta)+radius*radius);
    if(index==4) {
        index=0;
        for(i=1;i<4;i++)if(cataVisualLights[i].score<cataVisualLights[index].score)index=i;
        if(score<=cataVisualLights[index].score)return;
    } else ++cataVisualLightCount;
    cataVisualLights[index].position=position;
    cataVisualLights[index].rgb[0]=colRed(rgb)/255.0f;
    cataVisualLights[index].rgb[1]=colGreen(rgb)/255.0f;
    cataVisualLights[index].rgb[2]=colBlue(rgb)/255.0f;
    cataVisualLights[index].radius=radius;cataVisualLights[index].strength=strength;cataVisualLights[index].score=score;
}

static void cataVisualLightsCollect(Camera *camera)
{
    Node *node;real32 strength=catSDLWeaponLightStrength();
    cataVisualLightCount=0;
    if(strength<=0)return;
    for(node=universe.RenderList.head;node!=NULL;node=node->next) {
        SpaceObj *obj=(SpaceObj *)listGetStructOfNode(node);
        if(obj->header.objtype==OBJ_BulletType) {
            Bullet *bullet=(Bullet *)obj;
            /* Travelling rounds flash briefly; sustained beams retain a weaker source. */
            real32 pulse=1.0f-bullet->timelived/0.16f;
            if(bullet->lengthmag>500.0f && bullet->bulletType==BULLET_Beam) pulse=0.5f;
            if(pulse>0)cataVisualLightAdd(camera,obj->posinfo.position,bullet->bulletColor,650.0f,strength*pulse);
        } else if(obj->header.objtype==OBJ_EffectType) {
            Effect *effect=(Effect *)obj;
            /* Use the actual loaded death-event tables, including each race and derelicts. */
            if(effect->timeElapsed>=0 && effect->timeElapsed<0.6f &&
               cataVisualIsDeathEffect((etgeffectstatic *)effect->staticinfo))
                cataVisualLightAdd(camera,obj->posinfo.position,colRGB(255,155,70),1100.0f,
                    strength*(1.0f-effect->timeElapsed/0.6f));
        }
    }
}

/* Gather once from the map lights, never from screen pixels (which would
 * change the hull colour when the camera turns or the UI covers the sky).
 * Keep the original light direction and material response in both shading paths. */
static lightinfo cataMapLights[2];
static GLfloat cataMapDiffuse[2][4];
static real32 cataEnvironmentTint[3];
static sdword cataMapLightCount;
static bool32 cataDirectionalActive;
static void cataEnvironmentCollect(void)
{
    GLfloat ambient[4];
    real32 colour[3], peak, floor, strength=catSDLEnvironmentLightStrength();
    real32 star=catSDLStarLightStrength();
    sdword i,j;
    cataMapLightCount=0;
    for(j=0;j<3;j++)cataEnvironmentTint[j]=0;
    if(strength<=0 && star<=0)return;
    glGetFloatv(GL_LIGHT_MODEL_AMBIENT,ambient);
    for(j=0;j<3;j++)colour[j]=max(0.0f,ambient[j]);
    for(i=0;i<2 && lightGetInfo(i,&cataMapLights[i]);i++) {
        real32 brightness=0;
        for(j=0;j<3;j++)brightness=max(brightness,cataMapLights[i].diffuse[j]);
        /* Smooth, bounded gain: brighter authored suns get more emphasis.
         * Diffuse shading supplies the normal-dependent highlight, so backs
         * never acquire the direct-light boost. */
        for(j=0;j<3;j++) {
            colour[j]+=0.3f*max(0.0f,cataMapLights[i].diffuse[j]);
            cataMapDiffuse[i][j]=cataMapLights[i].diffuse[j]*(1.0f+star*brightness/(1.0f+brightness));
        }
        cataMapDiffuse[i][3]=cataMapLights[i].diffuse[3];
        ++cataMapLightCount;
    }
    peak=max(colour[0],max(colour[1],colour[2]));
    floor=min(colour[0],min(colour[1],colour[2]));
    if(peak>0.0001f)for(j=0;j<3;j++) {
        /* Only reinforce chromatic illumination; neutral maps stay neutral.
         * Preserve authored intensity instead of saturating faint colours. */
        cataEnvironmentTint[j]=strength*(colour[j]-floor)/(1.0f+peak);
    }
}

static GLfloat cataOldAmbient[4];
static bool32 cataAmbientActive;
static void cataVisualBeginSpaceObj(SpaceObj *obj)
{
    GLfloat ambient[4]; real32 tint[3]={0,0,0}; sdword i,j;
    cataAmbientActive=FALSE;
    cataDirectionalActive=FALSE;
    if((obj->header.objtype!=OBJ_ShipType && obj->header.objtype!=OBJ_AsteroidType &&
        obj->header.objtype!=OBJ_DerelictType && obj->header.objtype!=OBJ_MissileType) ||
       (obj->header.flags & (SOF_Cloaked|SOF_Dead))) return;
    for(j=0;j<3;j++)tint[j]=cataEnvironmentTint[j];
    if(catSDLStarLightStrength()>0 && cataMapLightCount>0) {
        for(i=0;i<cataMapLightCount;i++) {
            glLightfv(GL_LIGHT0+i,GL_DIFFUSE,cataMapDiffuse[i]);
            shSetLighting(i,cataMapDiffuse[i],cataMapLights[i].ambient);
        }
        cataDirectionalActive=TRUE;
    }
    for(i=0;obj->header.objtype==OBJ_ShipType && i<cataVisualLightCount;i++) {
        vector delta; real32 d,falloff; const cataVisualLight *light=&cataVisualLights[i];
        vecSub(delta,obj->posinfo.position,light->position);
        d=fsqrt(vecMagnitudeSquared(delta));
        d=max(0.0f,d-obj->staticinfo->staticCollInfo.collspheresize);
        falloff=max(0.0f,1.0f-d/light->radius);falloff*=falloff*light->strength;
        for(j=0;j<3;j++)tint[j]+=light->rgb[j]*falloff;
    }
    for(j=0;j<3;j++)tint[j]=min(tint[j],0.35f);
    if(tint[0]+tint[1]+tint[2]<=0.001f)return;
    glGetFloatv(GL_LIGHT_MODEL_AMBIENT,cataOldAmbient);
    for(j=0;j<3;j++)ambient[j]=cataOldAmbient[j]+tint[j];ambient[3]=cataOldAmbient[3];
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT,ambient);shVisualAmbientSet(tint);
    cataAmbientActive=TRUE;
}
static void cataVisualEndSpaceObj(void)
{
    sdword i;
    if(cataDirectionalActive) {
        for(i=0;i<cataMapLightCount;i++) {
            glLightfv(GL_LIGHT0+i,GL_DIFFUSE,cataMapLights[i].diffuse);
            shSetLighting(i,cataMapLights[i].diffuse,cataMapLights[i].ambient);
        }
        cataDirectionalActive=FALSE;
    }
    if(cataAmbientActive) {
        static const real32 black[3]={0,0,0};
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT,cataOldAmbient);shVisualAmbientSet(black);
        cataAmbientActive=FALSE;
    }
}

/* Four already-selected world-space sources also supply restrained HDR emission.
 * No extra simulation scan or per-bullet draw calls. Executed before tone map. */
static void cataVisualLightsDrawEmissive(void)
{
    sdword i;
    GLint oldMode;
    /* The lens-flare / nebula passes may leave different matrices active.
     * Re-establish the saved main camera matrices for these world emitters. */
    glGetIntegerv(GL_MATRIX_MODE,&oldMode);
    glMatrixMode(GL_PROJECTION);glPushMatrix();
    glLoadMatrixf((const GLfloat *)&rndProjectionMatrix);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();
    glLoadMatrixf((const GLfloat *)&rndCameraMatrix);
    for(i=0;i<cataVisualLightCount;i++) {
        const cataVisualLight *light=&cataVisualLights[i];
        float radius=light->radius*0.14f;
        if(radius>140.0f)radius=140.0f;
        if(radius<20.0f)radius=20.0f;
        catSDLDrawEngineHalo((const float *)&light->position,radius,light->rgb,
                             0.55f*light->strength);
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);glPopMatrix();
    glMatrixMode((GLenum)oldMode);
}

/* Nebula tendrils are translucent and rendered late without writing depth.
 * Ship trails also do not write depth.  Drawing the trails during each ship's
 * opaque pass lets the later tendril alpha blend cover even foreground engine
 * trails.  Keep ship geometry (and the original trail geometry) unchanged and
 * composite visible trails after the nebula with the hull depth buffer intact.
 * The list is transient: no Ship or trail pointers are persisted to saves. */
typedef struct CataDeferredEngineTrail
{
    Ship *ship;
    shiptrail *trail;
    sdword lod;
} CataDeferredEngineTrail;
static CataDeferredEngineTrail *cataDeferredEngineTrails = NULL;
static sdword cataDeferredEngineTrailCount = 0;
static sdword cataDeferredEngineTrailCapacity = 0;

static void cataQueueEngineTrail(Ship *ship, shiptrail *trail, sdword lod)
{
    sdword i;
    for (i = 0; i < cataDeferredEngineTrailCount; i++)
    {
        if (cataDeferredEngineTrails[i].trail == trail)
        {
            return; /* A ship can be visited in the transparent second pass. */
        }
    }
    if (cataDeferredEngineTrailCount == cataDeferredEngineTrailCapacity)
    {
        sdword capacity = cataDeferredEngineTrailCapacity + 64;
        /* Debug allocations track a name: NULL here crashes memStrncpy. */
        cataDeferredEngineTrails = memRealloc(cataDeferredEngineTrails,
            sizeof(*cataDeferredEngineTrails) * capacity, "DeferredEngineTrails", 0);
        cataDeferredEngineTrailCapacity = capacity;
    }
    cataDeferredEngineTrails[cataDeferredEngineTrailCount].ship = ship;
    cataDeferredEngineTrails[cataDeferredEngineTrailCount].trail = trail;
    cataDeferredEngineTrails[cataDeferredEngineTrailCount].lod = lod;
    cataDeferredEngineTrailCount++;
}

static void cataDrawDeferredEngineTrails(void)
{
    sdword i;
    GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
    GLboolean depthWrite;
    GLint previousMatrixMode;
    GLint previousDepthFunc;

    if (cataDeferredEngineTrailCount == 0) return;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
    glGetIntegerv(GL_DEPTH_FUNC, &previousDepthFunc);
    glGetIntegerv(GL_MATRIX_MODE, &previousMatrixMode);
    /* Nebula is drawn last in retail, without writing to the depth buffer.
     * Restore the original camera for engine trails so their world-space
     * positions are tested against the actual ship/solid geometry depth. */
    glMatrixMode(GL_PROJECTION); glPushMatrix();
    glLoadMatrixf((const GLfloat *)&rndProjectionMatrix);
    glMatrixMode(GL_MODELVIEW); glPushMatrix();
    glLoadMatrixf((const GLfloat *)&rndCameraMatrix);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    for (i = 0; i < cataDeferredEngineTrailCount; i++)
    {
        const CataDeferredEngineTrail *entry = &cataDeferredEngineTrails[i];
        if (entry->ship != NULL && entry->trail != NULL &&
            !(entry->ship->header.flags & SOF_Dead))
        {
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);
            trailDraw(&entry->ship->enginePosition, entry->trail, entry->lod, entry->ship->colorScheme);
        }
    }
    glDepthMask(depthWrite);
    glDepthFunc((GLenum)previousDepthFunc);
    if (!depthTest) glDisable(GL_DEPTH_TEST);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode((GLenum)previousMatrixMode);
    cataDeferredEngineTrailCount = 0;
}
