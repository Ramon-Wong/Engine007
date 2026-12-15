#include "functions.h"
#include <limits.h>


/* ---------- helpers ---------- */

static void glfw_error_callback(int code, const char *desc) {
	fprintf(stderr, "GLFW error %d: %s\n", code, desc);
}


static void framebuffer_size_callback(GLFWwindow *window, int width, int height) {
	(void)window;
	glViewport(0, 0, width, height);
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

	/* assets are resolved relative to the executable's directory */
	char scene_path[PATH_MAX];
	if (!asset_path("scene.xml", scene_path, sizeof(scene_path))) {
		fprintf(stderr, "Failed to resolve scene path\n");
		glfwDestroyWindow(window);
		glfwTerminate();
		return -1;
	}

	/* scene (camera, shader paths, objects) from XML */
	Scene scene;
	if (!scene_load(scene_path, &scene)) {
		scene_shutdown();
		glfwDestroyWindow(window);
		glfwTerminate();
		return -1;
	}

	/* shader program, using the paths named in the scene */
	char vs_path[PATH_MAX], fs_path[PATH_MAX];
	if (!asset_path(scene.vertex_shader, vs_path, sizeof(vs_path)) ||
		!asset_path(scene.fragment_shader, fs_path, sizeof(fs_path))) {
		fprintf(stderr, "Failed to resolve shader paths\n");
		scene_destroy(&scene);
		scene_shutdown();
		glfwDestroyWindow(window);
		glfwTerminate();
		return -1;
	}

	GLuint program = shader_create_program(vs_path, fs_path);
	if (!program) {
		scene_destroy(&scene);
		scene_shutdown();
		glfwDestroyWindow(window);
		glfwTerminate();
		return -1;
	}

	GLint loc_model = glGetUniformLocation(program, "uModel");
	GLint loc_view  = glGetUniformLocation(program, "uView");
	GLint loc_proj  = glGetUniformLocation(program, "uProj");

	double last_time = glfwGetTime();

	while (!glfwWindowShouldClose(window)) {
		if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
			glfwSetWindowShouldClose(window, GLFW_TRUE);

		double now = glfwGetTime();
		float dt = (float)(now - last_time);
		last_time = now;

		scene_update(&scene, dt);

		/* view + projection (projection recomputed so aspect follows window resizes) */
		glfwGetFramebufferSize(window, &fb_w, &fb_h);
		float aspect = (fb_h > 0) ? (float)fb_w / (float)fb_h : 1.0f;

		mat4 view, proj;
		camera_view(&scene.camera, view);
		camera_projection(&scene.camera, aspect, proj);

		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		glUseProgram(program);
		glUniformMatrix4fv(loc_view, 1, GL_FALSE, (const float *)view);
		glUniformMatrix4fv(loc_proj, 1, GL_FALSE, (const float *)proj);

		for (size_t i = 0; i < scene.object_count; i++) {
			mat4 model;
			object_model(&scene.objects[i], model);
			glUniformMatrix4fv(loc_model, 1, GL_FALSE, (const float *)model);
			mesh_draw(&scene.objects[i].mesh);
		}

		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	scene_destroy(&scene);
	scene_shutdown();
	glDeleteProgram(program);

	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;
}