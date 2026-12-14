#include <functions.h>



static void framebuffer_size_callback(GLFWwindow *window, int width, int height){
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
	glEnable(GL_FRAMEBUFFER_SRGB);
	glEnable(GL_MULTISAMPLE);

	return 1;
}


int main(void){

	if(!glfwInit()) {
		fprintf(stderr, "Failed to initialize GLFW\n");
		return -1;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_TRUE);	
	glfwWindowHint(GLFW_SAMPLES, 4);

	GLFWwindow *window = glfwCreateWindow(800, 600, "glTF tech Demo", NULL, NULL);
	if(!window){
		fprintf(stderr, "Failed to create GLFW window (check OpenGL 4.6 driver support)\n");
		glfwTerminate();
		return -1;
	}

	glfwMakeContextCurrent(window);
	glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

	/* Optional: initialize your OpenGL function loader here (e.g., gladLoadGL / gladLoadGLLoader)
	 * once you start calling OpenGL 4.6 functions. */

	if(!init_opengl()) {
		glfwDestroyWindow(window);
		glfwTerminate();
		return -1;
	}

	while(!glfwWindowShouldClose(window)){
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);

		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;
}