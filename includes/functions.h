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





#endif