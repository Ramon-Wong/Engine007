#ifndef FUNCTIONS_H
#define FUNCTIONS_H

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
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


#endif