#ifndef HIIGARA_ANDROID_GLES_H
#define HIIGARA_ANDROID_GLES_H

#include <GLES/gl.h>
#include <GLES/glext.h>

#define GL_QUADS   0x0007
#define GL_POLYGON 0x0009

void hwGLESBegin(GLenum mode);
void hwGLESEnd(void);
void hwGLESVertex(GLfloat x, GLfloat y, GLfloat z, GLfloat w);
void hwGLESColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void hwGLESNormal(GLfloat x, GLfloat y, GLfloat z);
void hwGLESTexCoord(GLfloat s, GLfloat t);

#define glBegin hwGLESBegin
#define glEnd hwGLESEnd
#define glColor4f hwGLESColor
static inline void glColor3f(GLfloat r, GLfloat g, GLfloat b) { hwGLESColor(r, g, b, 1.0f); }
#define glColor4ub(r,g,b,a) hwGLESColor((r)/255.0f, (g)/255.0f, (b)/255.0f, (a)/255.0f)
#define glColor3ub(r,g,b) glColor4ub((r), (g), (b), 255)
#define glNormal3f hwGLESNormal
#define glNormal3fv(v) hwGLESNormal((v)[0], (v)[1], (v)[2])
#define glTexCoord2f hwGLESTexCoord
#define glVertex2f(x,y) hwGLESVertex((x), (y), 0.0f, 1.0f)
#define glVertex3f(x,y,z) hwGLESVertex((x), (y), (z), 1.0f)
#define glVertex3fv(v) hwGLESVertex((v)[0], (v)[1], (v)[2], 1.0f)
#define glVertex4fv(v) hwGLESVertex((v)[0], (v)[1], (v)[2], (v)[3])
#define glFogi(pname,value) glFogf((pname), (GLfloat)(value))

#endif
