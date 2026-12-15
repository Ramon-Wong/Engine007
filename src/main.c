#include "functions.h"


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
	GLuint program = shader_create_program("shaders/cube.vert", "shaders/cube.frag");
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

		mesh_draw(&cube);

		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	mesh_destroy(&cube);
	glDeleteProgram(program);

	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;
}