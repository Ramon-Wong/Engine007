#ifndef FUNCTIONS_H
#define FUNCTIONS_H

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <limits.h>

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <cglm/cglm.h>
#include <stb_image.h>


// basic shader utilities
char            *   read_file(const char *);
GLuint              shader_create_program(const char *, const char *);

// basic shapes
typedef struct {
	GLuint  vao;
	GLuint  vbo;
	GLuint  ebo;
	GLsizei index_count;
} Mesh;

/* Unit cube centered at the origin (position + normal, 24 verts, 36 indices) */
Mesh                shape_create_cube(void);

void                mesh_draw(const Mesh *mesh);
void                mesh_destroy(Mesh *mesh);

/* Writes the directory containing the running executable into out.
 * Returns 1 on success, 0 on failure. (Linux only) */
int					get_executable_dir(char *out, size_t size);

/* Builds "<exe_dir>/<relative>" into out. Returns 1 on success, 0 on failure. */
int					asset_path(const char *relative, char *out, size_t size);


// scene (loaded from XML)
typedef struct {
	char   name[64];
	GLuint program;
	GLint  loc_model;   /* every shader uses uModel / uView / uProj */
	GLint  loc_view;
	GLint  loc_proj;
} ShaderEntry;

typedef struct {
	vec3  eye;
	vec3  target;
	vec3  up;
	float fov;          /* degrees */
	float near_plane;
	float far_plane;
} Camera;

typedef struct {
	Mesh  mesh;
	size_t shader;      /* index into Scene.shaders */
	/* config (from XML) */
	vec3  position;
	vec3  scale;
	vec3  spin_rate;    /* degrees per second, per axis */
	/* runtime state (never written back) */
	vec3  angle;        /* current rotation in degrees */
} SceneObject;

typedef struct {
	ShaderEntry  *shaders;
	size_t        shader_count;
	Camera        camera;
	SceneObject  *objects;
	size_t        object_count;
} Scene;

/* Needs a current GL context (builds shaders and meshes). Returns 1 on success, 0 on failure. */
int                 scene_load(const char *path, Scene *scene);
void                scene_destroy(Scene *scene);
void                scene_shutdown(void);   /* libxml2 global cleanup, call once at exit */

void                scene_update(Scene *scene, float dt);
void                scene_draw(Scene *scene, float aspect);

void                camera_view(Camera *cam, mat4 out);
void                camera_projection(Camera *cam, float aspect, mat4 out);
void                object_model(SceneObject *obj, mat4 out);

#endif