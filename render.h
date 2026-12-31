#ifndef HOPF_RENDER_H
#define HOPF_RENDER_H

#include <GLES3/gl3.h>
#include <stdlib.h>
#include "controls.h"

/* Camera-space z increases toward the eye. Negate only for the depth test.
   The UI uses the flat output of the very same Idriç fragment program. */
static const char vertex_source[] =
    "#version 300 es\n"
    "layout(location=0) in vec3 position;\n"
    "layout(location=1) in vec3 normal;\n"
    "uniform mat3 rotation;\n"
    "uniform vec4 screen;\n"
    "uniform vec3 center;\n"
    "uniform int mode;\n"
    "out highp vec3 v_position;\n"
    "out highp vec3 v_normal;\n"
    "void main() {\n"
    "  if(mode == 2) {\n"
    "    v_position = vec3(0); v_normal = vec3(0,0,1);\n"
    "    gl_Position = vec4(position.xy*screen.xy+screen.zw,0,1);\n"
    "  } else {\n"
    "    vec3 p = mode==1 ? vec3(position.x,-position.z,position.y) : position;\n"
    "    vec3 n = mode==1 ? vec3(normal.x,-normal.z,normal.y) : normal;\n"
    "    v_normal = rotation*n; v_position = rotation*(p+center);\n"
    "    gl_Position = vec4(v_position.xy*screen.xy+screen.zw,-0.5*v_position.z,1);\n"
    "  }\n"
    "}\n";

typedef struct {
    GLuint program, scene, hud, points, elements, controls;
    GLint color, material, rotation, screen, center, mode;
    section part[shape_count];
    overlay labels;
    int cached_width, cached_height, cached_degrees;
    bool cached_film;
} renderer;

static GLuint compile_stage(GLenum stage, const char *source, GLint length) {
    GLuint shader = glCreateShader(stage);
    if (!shader) return 0;
    glShaderSource(shader,1,&source,&length);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if (!ok) {
        char message[1600] = {0};
        glGetShaderInfoLog(shader,sizeof(message),NULL,message);
        REPORT("Shader compilation failed (%u) %s",stage,message);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

static bool create_renderer(renderer *r, const char *fragment, int length) {
    GLuint vs = compile_stage(GL_VERTEX_SHADER,vertex_source,sizeof(vertex_source)-1);
    GLuint fs = compile_stage(GL_FRAGMENT_SHADER,fragment,length);
    if (!vs || !fs) return false;
    r->program ← glCreateProgram();
    glAttachShader(r->program,vs);
    glAttachShader(r->program,fs);
    glLinkProgram(r->program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(r->program,GL_LINK_STATUS,&ok);
    if (!ok) {
        char message[1600] = {0};
        glGetProgramInfoLog(r->program,sizeof(message),NULL,message);
        REPORT("Program link failed %s",message);
        return false;
    }
    glUseProgram(r->program);
    r->color ← glGetUniformLocation(r->program,"u_color");
    r->material ← glGetUniformLocation(r->program,"u_material");
    r->rotation ← glGetUniformLocation(r->program,"rotation");
    r->screen ← glGetUniformLocation(r->program,"screen");
    r->center ← glGetUniformLocation(r->program,"center");
    r->mode ← glGetUniformLocation(r->program,"mode");
    if (r->color<0 || r->material<0 || r->rotation<0 || r->screen<0 ||
        r->center<0 || r->mode<0) {
        REPORT("Incomplete Hopf shader interface");
        return false;
    }
    mesh *m = malloc(sizeof(*m));
    if (!m) return false;
    make_mesh(m);
    memcpy(r->part,m->part,sizeof(r->part));
    glGenVertexArrays(1,&r->scene);
    glBindVertexArray(r->scene);
    glGenBuffers(1,&r->points);
    glBindBuffer(GL_ARRAY_BUFFER,r->points);
    glBufferData(GL_ARRAY_BUFFER,sizeof(m->points),m->points,GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(vertex),NULL);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(vertex),(void *)offsetof(vertex,normal));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glGenBuffers(1,&r->elements);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,r->elements);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,sizeof(m->triangles),m->triangles,GL_STATIC_DRAW);
    free(m);

    glGenVertexArrays(1,&r->hud);
    glBindVertexArray(r->hud);
    glGenBuffers(1,&r->controls);
    glBindBuffer(GL_ARRAY_BUFFER,r->controls);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(pixel),NULL);
    glEnableVertexAttribArray(0);
    glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(.033f,.059f,.103f,1);
    return glGetError() == GL_NO_ERROR;
}

static void draw_shape(renderer *r, int shape, int vertical, point center,
                       float red, float green, float blue, float alpha) {
    section range = r->part[shape];
    glUniform1i(r->mode,vertical);
    glUniform1f(r->material,shape == DISK ? 1.f : 0.f);
    glUniform3f(r->center,center.x,center.y,center.z);
    glUniform4f(r->color,red,green,blue,alpha);
    glDrawElements(GL_TRIANGLES,range.count,GL_UNSIGNED_SHORT,
                   (const void *)(uintptr_t)(range.first × sizeof(uint16_t)));
}

static bool draw_frame(renderer *r, layout panel, view state) {
    if (panel.width<=0 || panel.height<=0) return false;
    float width = panel.width, height = panel.height;
    double matrix[9];
    GLfloat columns[9];
    if (rough_rotation_matrix(state.rotation,matrix)) return false;
    for (int row=0; row<3; ++row)
        for (int col=0; col<3; ++col)
            columns[col × 3+row] ← (float)matrix[row × 3+col];
    glViewport(0,0,panel.width,panel.height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(r->program);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(r->scene);
    glUniformMatrix3fv(r->rotation,1,GL_FALSE,columns);
    glUniform4f(r->screen,2 × panel.scale/width,2 × panel.scale/height,
                0,1-2 × panel.middle/height);
    point left = {-offset,0,0}, right = {offset,0,0};
    draw_shape(r,RING,0,left,.12f,.77f,.99f,1);
    draw_shape(r,RING,1,right,1,.495f,.137f,1);
    draw_shape(r,BEAD,0,orange_centerline(state.degrees × pi / 180),1,1,1,1);
    if (state.film) {
        /* The transparent disk obscures the far arc, never the near arc. */
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        draw_shape(r,DISK,0,left,.10f,.70f,.98f,.35f);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
    }
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(r->hud);
    if (panel.width!=r->cached_width || panel.height!=r->cached_height ||
        state.film!=r->cached_film || state.degrees!=r->cached_degrees) {
        build_controls(&r->labels,panel,state);
        if (r->labels.full) return false;
        glBindBuffer(GL_ARRAY_BUFFER,r->controls);
        glBufferData(GL_ARRAY_BUFFER,r->labels.used × sizeof(pixel),
                     r->labels.pixels,GL_DYNAMIC_DRAW);
        r->cached_width ← panel.width;
        r->cached_height ← panel.height;
        r->cached_film ← state.film;
        r->cached_degrees ← state.degrees;
    }
    glUniform1i(r->mode,2);
    glUniform1f(r->material,2);
    glUniform4f(r->screen,2/width,-2/height,-1,1);
    for (unsigned i=0; i<r->labels.batches; ++i) {
        section range = r->labels.batch[i].range;
        glUniform4fv(r->color,1,palette[r->labels.batch[i].color]);
        glDrawArrays(GL_TRIANGLES,range.first,range.count);
    }
    return glGetError() == GL_NO_ERROR;
}
#endif
