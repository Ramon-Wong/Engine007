#include "functions.h"


char *read_file(const char *path) {
	FILE *f = fopen(path, "rb");

	if(!f) {
		fprintf(stderr, "Failed to open file: %s\n", path);
		return NULL;
	}

	fseek(f, 0, SEEK_END);
	long size = ftell(f);
	rewind(f);

	if(size < 0) {
		fprintf(stderr, "Failed to get size of file: %s\n", path);
		fclose(f);
		return NULL;
	}

	char *buffer = malloc((size_t)size + 1);
	if(!buffer) {
		fprintf(stderr, "Out of memory reading file: %s\n", path);
		fclose(f);
		return NULL;
	}

	size_t read = fread(buffer, 1, (size_t)size, f);
	fclose(f);

	if(read != (size_t)size) {
		fprintf(stderr, "Failed to read file: %s\n", path);
		free(buffer);
		return NULL;
	}

	buffer[size] = '\0';
	return buffer;
}


static GLuint compile_shader(GLenum type, const char *src, const char *name) {
	GLuint shader = glCreateShader(type);
	glShaderSource(shader, 1, &src, NULL);
	glCompileShader(shader);

	GLint ok = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[1024];
		glGetShaderInfoLog(shader, sizeof(log), NULL, log);
		fprintf(stderr, "Shader compile error (%s):\n%s\n", name, log);
		glDeleteShader(shader);
		return 0;
	}
	return shader;
}


GLuint shader_create_program(const char *vs_path, const char *fs_path) {
	char *vs_src = read_file(vs_path);
	char *fs_src = read_file(fs_path);

	if(!vs_src || !fs_src) {
		free(vs_src);
		free(fs_src);
		return 0;
	}

	GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src, vs_path);
	GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fs_src, fs_path);
	free(vs_src);
	free(fs_src);

	if(!vs || !fs) {
		glDeleteShader(vs); /* deleting 0 is silently ignored */
		glDeleteShader(fs);
		return 0;
	}

	GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glLinkProgram(prog);

	glDeleteShader(vs);
	glDeleteShader(fs);

	GLint ok = 0;
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[1024];
		glGetProgramInfoLog(prog, sizeof(log), NULL, log);
		fprintf(stderr, "Program link error (%s + %s):\n%s\n", vs_path, fs_path, log);
		glDeleteProgram(prog);
		return 0;
	}
	return prog;
}