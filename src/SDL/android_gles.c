#include <GLES/gl.h>
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "android_gles.h"
#undef glColor4f
#undef glNormal3f

typedef struct {
    GLfloat position[4];
    GLfloat color[4];
    GLfloat normal[3];
    GLfloat uv[2];
} ImmediateVertex;

static ImmediateVertex current = {
    .color = {1, 1, 1, 1},
    .normal = {0, 0, 1}
};
static ImmediateVertex *vertices;
static size_t count, capacity;
static GLenum drawMode;
static bool recording, outOfMemory;

void hwGLESBegin(GLenum mode)
{
    drawMode = mode;
    recording = true;
    count = 0;
    outOfMemory = false;
}

void hwGLESEnd(void)
{
    recording = false;
    if (count && !outOfMemory) {
        GLint buffer;
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buffer);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        glEnableClientState(GL_NORMAL_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glVertexPointer(4, GL_FLOAT, sizeof(*vertices), vertices[0].position);
        glColorPointer(4, GL_FLOAT, sizeof(*vertices), vertices[0].color);
        glNormalPointer(GL_FLOAT, sizeof(*vertices), vertices[0].normal);
        glTexCoordPointer(2, GL_FLOAT, sizeof(*vertices), vertices[0].uv);
        if (drawMode == GL_QUADS) {
            for (size_t first = 0; first + 4 <= count; first += 4)
                glDrawArrays(GL_TRIANGLE_FAN, (GLint)first, 4);
        } else {
            glDrawArrays(drawMode == GL_POLYGON ? GL_TRIANGLE_FAN : drawMode, 0, (GLsizei)count);
        }
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisableClientState(GL_NORMAL_ARRAY);
        glDisableClientState(GL_COLOR_ARRAY);
        glDisableClientState(GL_VERTEX_ARRAY);
        glBindBuffer(GL_ARRAY_BUFFER, (GLuint)buffer);
    }
    glColor4f(current.color[0], current.color[1], current.color[2], current.color[3]);
    glNormal3f(current.normal[0], current.normal[1], current.normal[2]);
}

void hwGLESVertex(GLfloat x, GLfloat y, GLfloat z, GLfloat w)
{
    if (!recording || outOfMemory) return;
    if (count == capacity) {
        size_t next = capacity ? capacity * 2 : 256;
        ImmediateVertex *storage = realloc(vertices, next * sizeof(*vertices));
        if (!storage) {
            SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Could not grow GLES vertex buffer");
            outOfMemory = true;
            return;
        }
        vertices = storage;
        capacity = next;
    }
    current.position[0] = x;
    current.position[1] = y;
    current.position[2] = z;
    current.position[3] = w;
    vertices[count++] = current;
}

void hwGLESColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
{
    GLfloat rgba[] = {r, g, b, a};
    memcpy(current.color, rgba, sizeof(rgba));
    if (!recording) glColor4f(r, g, b, a);
}

void hwGLESNormal(GLfloat x, GLfloat y, GLfloat z)
{
    GLfloat normal[] = {x, y, z};
    memcpy(current.normal, normal, sizeof(normal));
    if (!recording) glNormal3f(x, y, z);
}

void hwGLESTexCoord(GLfloat s, GLfloat t)
{
    current.uv[0] = s;
    current.uv[1] = t;
}
