#include "functions.h"

/* ---------- shaders ---------- */

static const char *vertex_src =
	"#version 430 core\n"
	"layout(location = 0) in vec3 aPos;\n"
	"layout(location = 1) in vec3 aNormal;\n"
	"uniform mat4 uModel;\n"
	"uniform mat4 uView;\n"
	"uniform mat4 uProj;\n"
	"out vec3 vNormal;\n"
	"void main() {\n"
	"    /* model is rotation-only, so mat3(uModel) is a valid normal matrix */\n"
	"    vNormal = mat3(uModel) * aNormal;\n"
	"    gl_Position = uProj * uView * uModel * vec4(aPos, 1.0);\n"
	"}\n";

static const char *fragment_src =
	"#version 430 core\n"
	"in vec3 vNormal;\n"
	"out vec4 FragColor;\n"
	"void main() {\n"
	"    vec3 n = normalize(vNormal);\n"
	"    vec3 lightDir = normalize(vec3(0.5, 0.8, 0.6));\n"
	"    float diff = max(dot(n, lightDir), 0.0);\n"
	"    float light = 0.25 + 0.75 * diff;          /* ambient + diffuse */\n"
	"    FragColor = vec4(vec3(1.0) * light, 1.0);  /* white material */\n"
	"}\n";

/* ---------- cube data: 24 vertices (pos + normal), 36 indices ---------- */

static const float cube_vertices[] = {
	/* +X */
	 0.5f,-0.5f,-0.5f,  1, 0, 0,
	 0.5f, 0.5f,-0.5f,  1, 0, 0,
	 0.5f, 0.5f, 0.5f,  1, 0, 0,
	 0.5f,-0.5f, 0.5f,  1, 0, 0,
	/* -X */
	-0.5f,-0.5f, 0.5f, -1, 0, 0,
	-0.5f, 0.5f, 0.5f, -1, 0, 0,
	-0.5f, 0.5f,-0.5f, -1, 0, 0,
	-0.5f,-0.5f,-0.5f, -1, 0, 0,
	/* +Y */
	-0.5f, 0.5f,-0.5f,  0, 1, 0,
	-0.5f, 0.5f, 0.5f,  0, 1, 0,
	 0.5f, 0.5f, 0.5f,  0, 1, 0,
	 0.5f, 0.5f,-0.5f,  0, 1, 0,
	/* -Y */
	-0.5f,-0.5f, 0.5f,  0,-1, 0,
	-0.5f,-0.5f,-0.5f,  0,-1, 0,
	 0.5f,-0.5f,-0.5f,  0,-1, 0,
	 0.5f,-0.5f, 0.5f,  0,-1, 0,
	/* +Z */
	-0.5f,-0.5f, 0.5f,  0, 0, 1,
	 0.5f,-0.5f, 0.5f,  0, 0, 1,
	 0.5f, 0.5f, 0.5f,  0, 0, 1,
	-0.5f, 0.5f, 0.5f,  0, 0, 1,
	/* -Z */
	 0.5f,-0.5f,-0.5f,  0, 0,-1,
	-0.5f,-0.5f,-0.5f,  0, 0,-1,
	-0.5f, 0.5f,-0.5f,  0, 0,-1,
	 0.5f, 0.5f,-0.5f,  0, 0,-1,
};

static const unsigned int cube_indices[] = {
	 0, 1, 2,   0, 2, 3,
	 4, 5, 6,   4, 6, 7,
	 8, 9,10,   8,10,11,
	12,13,14,  12,14,15,
	16,17,18,  16,18,19,
	20,21,22,  20,22,23,
};

/* ---------- helpers ---------- */

static void glfw_error_callback(int code, const char *desc) {
	fprintf(stderr, "GLFW error %d: %s\n", code, desc);
}


static void framebuffer_size_callback(GLFWwindow *window, int width, int height) {
	(void)window;
	glViewport(0, 0, width, height);
}

static GLuint compile_shader(GLenum type, const char *src) {
	GLuint shader = glCreateShader(type);
	glShaderSource(shader, 1, &src, NULL);
	glCompileShader(shader);

	GLint ok = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[1024];
		glGetShaderInfoLog(shader, sizeof(log), NULL, log);
		fprintf(stderr, "Shader compile error:\n%s\n", log);
		glDeleteShader(shader);
		return 0;
	}
	return shader;
}


static GLuint create_program(const char *vs_src, const char *fs_src) {
	GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src);
	GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fs_src);
	if (!vs || !fs) return 0;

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
		fprintf(stderr, "Program link error:\n%s\n", log);
		glDeleteProgram(prog);
		return 0;
	}
	return prog;
}


static int init_opengl(void) {
	glewExperimental = GL_TRUE;
	GLenum err = glewInit();
	if (err != GLEW_OK) {
		fprintf(stderr, "Failed to initialize GLEW: %s\n", glewGetErrorString(err));
		return 0;
	}

	/* Clear any benign OpenGL error generated during core-profile GLEW init */
	while (glGetError() != GL_NO_ERROR) {}

	printf("OpenGL Version: %s\n", glGetString(GL_VERSION));
	printf("GLSL Version:   %s\n", glGetString(GL_SHADING_LANGUAGE_VERSION));
	printf("Renderer:       %s\n", glGetString(GL_RENDERER));

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_CULL_FACE);        /* cube faces are wound CCW from outside */
	glEnable(GL_FRAMEBUFFER_SRGB);
	glEnable(GL_MULTISAMPLE);

	return 1;
}

/* ---------- main ---------- */

int main(void) {
	glfwSetErrorCallback(glfw_error_callback);

	if (!glfwInit()) {
		fprintf(stderr, "Failed to initialize GLFW\n");
		return -1;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_TRUE);
	glfwWindowHint(GLFW_SAMPLES, 4);

	GLFWwindow *window = glfwCreateWindow(800, 600, "glTF tech Demo", NULL, NULL);
	if (!window) {
		fprintf(stderr, "Failed to create GLFW window (check OpenGL 4.3 driver support)\n");
		glfwTerminate();
		return -1;
	}

	glfwMakeContextCurrent(window);
	glfwSwapInterval(1); /* vsync */
	glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

	if (!init_opengl()) {
		glfwDestroyWindow(window);
		glfwTerminate();
		return -1;
	}

	/* initial viewport (HiDPI-safe) */
	int fb_w, fb_h;
	glfwGetFramebufferSize(window, &fb_w, &fb_h);
	glViewport(0, 0, fb_w, fb_h);

	/* shader program */
	GLuint program = create_program(vertex_src, fragment_src);
	if (!program) {
		glfwDestroyWindow(window);
		glfwTerminate();
		return -1;
	}
	GLint loc_model = glGetUniformLocation(program, "uModel");
	GLint loc_view  = glGetUniformLocation(program, "uView");
	GLint loc_proj  = glGetUniformLocation(program, "uProj");

	/* cube buffers */
	GLuint vao, vbo, ebo;
	glGenVertexArrays(1, &vao);
	glGenBuffers(1, &vbo);
	glGenBuffers(1, &ebo);

	glBindVertexArray(vao);

	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(cube_vertices), cube_vertices, GL_STATIC_DRAW);

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(cube_indices), cube_indices, GL_STATIC_DRAW);

	GLsizei stride = 6 * sizeof(float);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void *)0);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void *)(3 * sizeof(float)));
	glEnableVertexAttribArray(1);

	glBindVertexArray(0);

	/* camera (constant) */
	mat4 view;
	glm_lookat((vec3){0.0f, 0.0f, 3.5f},   /* eye    */
	           (vec3){0.0f, 0.0f, 0.0f},   /* target */
	           (vec3){0.0f, 1.0f, 0.0f},   /* up     */
	           view);

	while (!glfwWindowShouldClose(window)) {
		if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
			glfwSetWindowShouldClose(window, GLFW_TRUE);

		float t = (float)glfwGetTime();

		/* projection (recomputed so aspect follows window resizes) */
		glfwGetFramebufferSize(window, &fb_w, &fb_h);
		float aspect = (fb_h > 0) ? (float)fb_w / (float)fb_h : 1.0f;
		mat4 proj;
		glm_perspective(glm_rad(45.0f), aspect, 0.1f, 100.0f, proj);

		/* model: spin around all three axes at different rates */
		mat4 model;
		glm_mat4_identity(model);
		glm_rotate(model, t * 0.9f, (vec3){1.0f, 0.0f, 0.0f});
		glm_rotate(model, t * 0.6f, (vec3){0.0f, 1.0f, 0.0f});
		glm_rotate(model, t * 0.4f, (vec3){0.0f, 0.0f, 1.0f});

		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		glUseProgram(program);
		glUniformMatrix4fv(loc_model, 1, GL_FALSE, (const float *)model);
		glUniformMatrix4fv(loc_view,  1, GL_FALSE, (const float *)view);
		glUniformMatrix4fv(loc_proj,  1, GL_FALSE, (const float *)proj);

		glBindVertexArray(vao);
		glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, 0);

		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	glDeleteVertexArrays(1, &vao);
	glDeleteBuffers(1, &vbo);
	glDeleteBuffers(1, &ebo);
	glDeleteProgram(program);

	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;
}