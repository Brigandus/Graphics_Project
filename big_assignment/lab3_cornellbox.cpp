#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

#include <render/shader.h>
#define STB_IMAGE_IMPLEMENTATION

#include <vector>
#include <iostream>
#define _USE_MATH_DEFINES
#include <math.h>

#include <variant>
#include <array>
#include <iterator>
#include <algorithm>
#include <stdexcept>

#include <random>

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <stb/stb_image.h>

#include <cmath>

static GLFWwindow *window;
static int windowWidth = 1024;
static int windowHeight = 768;

static void key_callback(GLFWwindow *window, int key, int scancode, int action, int mode);
static void cursor_callback(GLFWwindow *window, double xpos, double ypos);

// OpenGL camera view parameters
static bool f3_view = false;
static glm::vec3 eye_center(0, 100, 0);
static glm::vec3 lookat(278.0f, 273.0f, 280.0f); //centre of the box
static glm::vec3 up(0.0f, 1.0f, 0.0f);
static float FoV = 45.0f;
static float zNear = 1.0f;
static float zFar = 3000.0f; 

//AI---------------------------------------
static glm::vec3 cameraFront(0.0f, 0.0f, -1.0f);
static float cameraYaw = 0.0f;
static float cameraPitch = 0.0f;
static bool firstMouse = true;
static double lastMouseX = 0.0;
static double lastMouseY = 0.0;
//-----------------------------------------
static float f3_val = 50.0f;

// Lighting control 
//const glm::vec3 wave500(0.0f, 255.0f, 146.0f);
//const glm::vec3 wave600(255.0f, 190.0f, 0.0f);
//const glm::vec3 wave700(205.0f, 0.0f, 0.0f);
static glm::vec3 lightIntensity = glm::vec3 (1.0f);
static glm::vec3 lightPosition(0.0f, 100.0f, 0.0f);
static glm::vec3 lightDirection(0.0f, 0.0f, -1.0f);

//light POV
glm::mat4 lightViewMatrix;
glm::mat4 lightProjectionMatrix;
glm::mat4 lightSpaceMatrix;

// Shadow mapping
static glm::vec3 lightUp(0, 0, 1);
static int shadowMapWidth = 0;
static int shadowMapHeight = 0;
static GLuint shadowFBO;        //frame buffer
static GLuint shadowDepthTexture;//depth cals from light POV
static bool shadowPass = false;
static GLint depthMvpMatrixID = -1;
static GLuint depthProgramID = 0;


//Resolution of shadow map
static int SHADOW_WIDTH = 1024;
static int SHADOW_HEIGHT = 1024;

//scale for rooms/objects
static int SCALE = 100;


//NOTE: AI suggestion - Parameters for the light's perspective projection.
static float depthFoV = 45.0f;
static float depthNear = 1.0f;
static float depthFar = 2500.0f;

// Helper flag and function to save depth maps for debugging
static bool saveDepth = false;

static GLuint LoadTextureTileBox(const char *texture_file_path) {
    int w, h, channels;
    uint8_t* img = stbi_load(texture_file_path, &w, &h, &channels, 3);
    GLuint texture;
    glGenTextures(1, &texture);  
    glBindTexture(GL_TEXTURE_2D, texture);  

    // To tile textures on a box, we set wrapping to repeat
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);	
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    if (img) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, img);
        glGenerateMipmap(GL_TEXTURE_2D);
    } else {
        std::cout << "Failed to load texture " << texture_file_path << std::endl;
    }
    stbi_image_free(img);

    return texture;
}

//AI suggestion------------------------------------------------
static GLuint boxProgramID = 0;
static GLuint wallTextureID = 0;
static GLuint floorTextureID = 0;

static GLuint getBoxProgram()
{
    if (boxProgramID == 0) {
        boxProgramID = LoadShadersFromFile(
            "../big_assignment/box.vert",
            "../big_assignment/box.frag");
    }
    return boxProgramID;
}

static GLuint getTexture(int type)
{
    GLuint& textureID = (type == 0) ? wallTextureID : floorTextureID;
    if (textureID == 0) {
        const char* path = (type == 0)
            ? "../big_assignment/red_brick_diff_4k.jpg"
            : "../big_assignment/interior_tiles_diff_4k.jpg";
        textureID = LoadTextureTileBox(path);
    }
    return textureID;
}
//---------------------------------------------------------------


// This function retrieves and stores the depth map of the default frame buffer 
// or a particular frame buffer (indicated by FBO ID) to a PNG image.
static void saveDepthTexture(GLuint fbo, std::string filename) {
    int width = shadowMapWidth;
    int height = shadowMapHeight;
	if (shadowMapWidth == 0 || shadowMapHeight == 0) {
		width = windowWidth;
		height = windowHeight;
	}
    int channels = 3; 
    
    std::vector<float> depth(width * height);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    //NOTE: AI suggestion - GL_DEPTH_COMPONENT is the glReadPixels format, not a glReadBuffer selector.
    glReadPixels(0, 0, width, height, GL_DEPTH_COMPONENT, GL_FLOAT, depth.data());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    std::vector<unsigned char> img(width * height * 3);
    for (int i = 0; i < width * height; ++i) img[3*i] = img[3*i+1] = img[3*i+2] = depth[i] * 255;

    stbi_write_png(filename.c_str(), width, height, channels, img.data(), width * channels);
}

//AI_------------------------------------------
static void updateCameraFront()
{
    glm::vec3 direction(
        std::cos(glm::radians(cameraYaw)) * std::cos(glm::radians(cameraPitch)),
        std::sin(glm::radians(cameraPitch)),
        std::sin(glm::radians(cameraYaw)) * std::cos(glm::radians(cameraPitch))
    );
    cameraFront = glm::normalize(direction);
}

static void processMovement(float deltaTime)
{
    const float speed = 500.0f * deltaTime;
    glm::vec3 forward = glm::normalize(glm::vec3(cameraFront.x, 0.0f, cameraFront.z));
    glm::vec3 right = glm::normalize(glm::cross(forward, up));

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) eye_center += forward * speed;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) eye_center -= forward * speed;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) eye_center += right * speed;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) eye_center -= right * speed;
}
//AI--------------------------------------------

struct CornellBox {

	// Refer to original Cornell Box data 
	// from https://www.graphics.cornell.edu/online/box/data.html
    
    //Creates walls for all sides except front, giving user a clear view inside
	GLfloat vertex_buffer_data[60] = {
		// Floor 
		552.8, 0.0,   0.0,   
          0.0, 0.0,   0.0,
          0.0, 0.0, 559.2,
        549.6, 0.0, 559.2,
		// Ceiling
		556.0, 548.8, 0.0,   
        556.0, 548.8, 559.2,
          0.0, 548.8, 559.2,
          0.0, 548.8,   0.0,

		// Left wall 
		552.8,   0.0,   0.0, 
        549.6,   0.0, 559.2,
        556.0, 548.8, 559.2,
        556.0, 548.8,   0.0,

		// Right wall 
        0.0,   0.0, 559.2,   
        0.0,   0.0,   0.0,
        0.0, 548.8,   0.0,
        0.0, 548.8, 559.2,

		// Back wall 
		549.6,   0.0, 559.2, 
          0.0,   0.0, 559.2,
          0.0, 548.8, 559.2,
        556.0, 548.8, 559.2
	};

	// TODO: set vertex normals properly
	GLfloat normal_buffer_data[60] = {
		// Floor 
		0.0, 1.0, 0.0,   
		0.0, 1.0, 0.0,
		0.0, 1.0, 0.0,
		0.0, 1.0, 0.0,

		// Ceiling
		0.0, -1.0, 0.0,   
		0.0, -1.0, 0.0,
		0.0, -1.0, 0.0,
		0.0, -1.0, 0.0,

		// Left wall points to right
		-1.0, 0.0, 0.0,   
		-1.0, 0.0, 0.0,
		-1.0, 0.0, 0.0,
		-1.0, 0.0, 0.0,

		// Right wall points to left
		1.0, 0.0, 0.0,   
		1.0, 0.0, 0.0,
		1.0, 0.0, 0.0,
		1.0, 0.0, 0.0,

		// Back wall points toward user
		0.0, 0.0, -1.0,   
		0.0, 0.0, -1.0,
		0.0, 0.0, -1.0,
		0.0, 0.0, -1.0
	};

	GLfloat color_buffer_data[60] = {
		// Floor
		1.0, 1.0, 1.0,   
		1.0, 1.0, 1.0,
		1.0, 1.0, 1.0,
		1.0, 1.0, 1.0,

		// Ceiling
		1.0, 1.0, 1.0,   
		1.0, 1.0, 1.0,
		1.0, 1.0, 1.0,
		1.0, 1.0, 1.0,

		// Left wall
		1.0f, 0.0f, 0.0f, 
		1.0f, 0.0f, 0.0f,
		1.0f, 0.0f, 0.0f,
		1.0f, 0.0f, 0.0f,

		// Right wall
		0.0f, 1.0f, 0.0f, 
		0.0f, 1.0f, 0.0f, 
		0.0f, 1.0f, 0.0f, 
		0.0f, 1.0f, 0.0f, 

		// Back wall
		1.0, 1.0, 1.0,   
		1.0, 1.0, 1.0,
		1.0, 1.0, 1.0,
		1.0, 1.0, 1.0
	};

	GLuint index_buffer_data[30] = {
		0, 1, 2, 	
		0, 2, 3, 
		
		4, 5, 6, 
		4, 6, 7, 

		8, 9, 10, 
		8, 10, 11, 

		12, 13, 14, 
		12, 14, 15, 

		16, 17, 18, 
		16, 18, 19
	};

	// OpenGL buffers
	GLuint vertexArrayID; 
	GLuint vertexBufferID; 
	GLuint indexBufferID; 
	GLuint colorBufferID;
	GLuint normalBufferID;

	// Shader variable IDs
	GLuint mvpMatrixID;
	GLuint lightPositionID;
	GLuint lightIntensityID;
	GLuint programID;

	void initialize() {
		// Create a vertex array object
		glGenVertexArrays(1, &vertexArrayID);
		glBindVertexArray(vertexArrayID);

		// Create a vertex buffer object to store the vertex data		
		glGenBuffers(1, &vertexBufferID);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
		glBufferData(GL_ARRAY_BUFFER, sizeof(vertex_buffer_data), vertex_buffer_data, GL_STATIC_DRAW);

		// Create a vertex buffer object to store the color data
		glGenBuffers(1, &colorBufferID);
		glBindBuffer(GL_ARRAY_BUFFER, colorBufferID);
		glBufferData(GL_ARRAY_BUFFER, sizeof(color_buffer_data), color_buffer_data, GL_STATIC_DRAW);

		// Create a vertex buffer object to store the vertex normals		
		glGenBuffers(1, &normalBufferID);
		glBindBuffer(GL_ARRAY_BUFFER, normalBufferID);
		glBufferData(GL_ARRAY_BUFFER, sizeof(normal_buffer_data), normal_buffer_data, GL_STATIC_DRAW);

		// Create an index buffer object to store the index data that defines triangle faces
		glGenBuffers(1, &indexBufferID);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(index_buffer_data), index_buffer_data, GL_STATIC_DRAW);

		// Create and compile our GLSL program from the shaders
		programID = LoadShadersFromFile("../big_assignment/box.vert", "../big_assignment/box.frag");
		if (programID == 0)
		{
			std::cerr << "Failed to load shaders." << std::endl;
		}

		// Get a handle for our "MVP" uniform
		mvpMatrixID = glGetUniformLocation(programID, "MVP");
		lightPositionID = glGetUniformLocation(programID, "lightPosition");
		lightIntensityID = glGetUniformLocation(programID, "lightIntensity");
	}

	//NOTE: AI suggestion - Extended this method to receive the light-space matrix for shadow lookup.
	void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix) {
		glUseProgram(programID);
		glBindVertexArray(vertexArrayID);

		//NOTE: AI suggestion - Pass light-space coordinates to the normal fragment shader.
	//	GLint lightSpaceMatrixID = glGetUniformLocation(programID, "lightSpaceMatrix");
	//	glUniformMatrix4fv(lightSpaceMatrixID, 1, GL_FALSE, &lightMatrix[0][0]);

		//NOTE: AI suggestion - The shadow depth texture is sampled from texture unit 0.
	//	glActiveTexture(GL_TEXTURE0);
	//	glBindTexture(GL_TEXTURE_2D, shadowDepthTexture);
	//	GLint shadowMapID = glGetUniformLocation(programID, "shadowMap");
	//	glUniform1i(shadowMapID, 0);

		glEnableVertexAttribArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);

		glEnableVertexAttribArray(1);
		glBindBuffer(GL_ARRAY_BUFFER, colorBufferID);
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0);

		glEnableVertexAttribArray(2);
		glBindBuffer(GL_ARRAY_BUFFER, normalBufferID);
		glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 0, 0);

		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);

		// Set model-view-projection matrix
		glm::mat4 mvp = cameraMatrix;
		glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);

		// Set light data 
	//	glUniform3fv(lightPositionID, 1, &lightPosition[0]);
	//	glUniform3fv(lightIntensityID, 1, &lightIntensity[0]);

		// Draw the box
		glDrawElements(
			GL_TRIANGLES,      // mode
			30,    			   // number of indices
			GL_UNSIGNED_INT,   // type
			(void*)0           // element array buffer offset
		);

		glDisableVertexAttribArray(0);
		glDisableVertexAttribArray(1);
		glDisableVertexAttribArray(2);
	}


	//NOTE: AI suggestion - Render this object's positions using the depth-only shader.
	// Only attribute 0 (vertex position) is needed for the shadow-map pass.
	//void renderDepth(GLuint depthProgram, const glm::mat4& lightMatrix) {
	//	glUseProgram(depthProgram);
	//	GLint lightMatrixID = glGetUniformLocation(depthProgram, "lightSpaceMatrix");
	//	glUniformMatrix4fv(lightMatrixID, 1, GL_FALSE, &lightMatrix[0][0]);

	//	glBindVertexArray(vertexArrayID);
	//	glEnableVertexAttribArray(0);
	//	glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
	//	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);
	//	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);

	//	glDrawElements(GL_TRIANGLES, 30, GL_UNSIGNED_INT, (void*)0);
	//	glDisableVertexAttribArray(0);
	//}

	void cleanup() {
		glDeleteBuffers(1, &vertexBufferID);
		glDeleteBuffers(1, &colorBufferID);
		glDeleteBuffers(1, &indexBufferID);
		glDeleteBuffers(1, &normalBufferID);
		glDeleteVertexArrays(1, &vertexArrayID);
		glDeleteProgram(programID);
	}
}; 

struct Wall {

    glm::vec3 position;
    float rotation;
    glm::vec3 scale;


	// Refer to original Cornell Box data 
	// from https://www.graphics.cornell.edu/online/box/data.html
    
    //Creates walls for all sides except front, giving user a clear view inside
	GLfloat vertex_buffer_data[72] = {

		// Front face
		-1.0f, -1.0f, 1.0f, 
		1.0f, -1.0f, 1.0f, 
		1.0f, 1.0f, 1.0f, 
		-1.0f, 1.0f, 1.0f, 
		
		// Back face 
		1.0f, -1.0f, -20.0f, 
		-1.0f, -1.0f, -20.0f, 
		-1.0f, 1.0f, -20.0f, 
		1.0f, 1.0f, -20.0f,
		
		// Left face
		-1.0f, -1.0f, -20.0f, 
		-1.0f, -1.0f, 1.0f, 
		-1.0f, 1.0f, 1.0f, 
		-1.0f, 1.0f, -20.0f, 

		// Right face 
		1.0f, -1.0f, 1.0f, 
		1.0f, -1.0f, -20.0f, 
		1.0f, 1.0f, -20.0f, 
		1.0f, 1.0f, 1.0f,

		// Top face
		-1.0f, 1.0f, 1.0f, 
		1.0f, 1.0f, 1.0f, 
		1.0f, 1.0f, -20.0f, 
		-1.0f, 1.0f, -20.0f, 

		// Bottom face
		-1.0f, -1.0f, -20.0f, 
		1.0f, -1.0f, -20.0f, 
		1.0f, -1.0f, 1.0f, 
		-1.0f, -1.0f, 1.0f, 
	};

	// TODO: set vertex normals properly
	GLfloat normal_buffer_data[72] = {

        // front 
		0.0, 0.0, 1.0,   
		0.0, 0.0, 1.0,
		0.0, 0.0, 1.0,
		0.0, 0.0, 1.0,

        // Back wall 
		0.0, 0.0, -1.0,   
		0.0, 0.0, -1.0,
		0.0, 0.0, -1.0,
		0.0, 0.0, -1.0,

        // left
		-1.0, 0.0, 0.0,   
		-1.0, 0.0, 0.0,
		-1.0, 0.0, 0.0,
		-1.0, 0.0, 0.0,

        // Right wall 
		1.0, 0.0, 0.0,   
		1.0, 0.0, 0.0,
		1.0, 0.0, 0.0,
		1.0, 0.0, 0.0,

		// ceiling
		0.0, 1.0, 0.0,   
		0.0, 1.0, 0.0,
		0.0, 1.0, 0.0,
		0.0, 1.0, 0.0,

        // floor
        0.0, -1.0, 0.0,   
		0.0, -1.0, 0.0,
		0.0, -1.0, 0.0,
		0.0, -1.0, 0.0
    };

	GLfloat color_buffer_data[72] = {
		// front
		1.0f, 1.0f, 0.0f,
		1.0f, 1.0f, 0.0f,
		1.0f, 1.0f, 0.0f,
		1.0f, 1.0f, 0.0f,

		// back
		1.0f, 0.0f, 0.0f,
		1.0f, 0.0f, 0.0f,
		1.0f, 0.0f, 0.0f,
		1.0f, 0.0f, 0.0f,

		// Left 
		0.0f, 1.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		0.0f, 1.0f, 0.0f,

		// Right 
		1.0f, 1.0f, 1.0f,
		1.0f, 1.0f, 1.0f,
		1.0f, 1.0f, 1.0f,
		1.0f, 1.0f, 1.0f,

		// top
		0.0f, 1.0f, 1.0f,
		0.0f, 1.0f, 1.0f,
		0.0f, 1.0f, 1.0f,
		0.0f, 1.0f, 1.0f,
        
        // bottom
		1.0f, 0.0f, 1.0f,
		1.0f, 0.0f, 1.0f,
		1.0f, 0.0f, 1.0f,
		1.0f, 0.0f, 1.0f
	};

	GLuint index_buffer_data[36] = {
		0, 1, 2, 	
		0, 2, 3, 
		
		4, 5, 6, 
		4, 6, 7, 

		8, 9, 10, 
		8, 10, 11, 

		12, 13, 14, 
		12, 14, 15, 

		16, 17, 18, 
		16, 18, 19,

        20, 21, 22, 
		20, 22, 23 
	};

    GLfloat uv_buffer_data[48]
    {
        // Front
        0.0f, 1.0f,
        1.0f, 1.0f,
        1.0f, 0.0f,
        0.0f, 0.0f,
        // Back
        0.0f, 1.0f,
        1.0f, 1.0f,
        1.0f, 0.0f,
        0.0f, 0.0f,
        // Left
        0.0f, 1.0f,
        1.0f, 1.0f,
        1.0f, 0.0f,
        0.0f, 0.0f,
        // Right
        0.0f, 1.0f,
        1.0f, 1.0f,
        1.0f, 0.0f,
        0.0f, 0.0f,
        // Top - we do not want texture the top
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
        // Bottom - we do not want texture the bottom
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
    };

	// OpenGL buffers
	GLuint vertexArrayID; 
	GLuint vertexBufferID; 
	GLuint indexBufferID; 
	GLuint colorBufferID;
	GLuint normalBufferID;
    
	GLuint uvBufferID;
	GLuint textureID;

	// Shader variable IDs
	GLuint mvpMatrixID;
	GLuint lightPositionID;
	GLuint lightIntensityID;
	GLuint programID;
    GLuint lightDirectionID;

	GLuint textureSamplerID;

    //light
    GLuint modelMatrixID;
    GLuint normalMatrixID;
    GLuint lightSpaceMatrixID;
    GLuint shadowMapID;

	void initialize(glm::vec3 position, glm::vec3 scale, float rotation) {

        this->position = position;
        this->rotation = rotation;
        this->scale = scale;

        //for (int i = 0; i < 24; ++i){
        //    uv_buffer_data[2*i+1] *= 1;
        //    uv_buffer_data[2*i] *= 1;
        //}    

		// Create a vertex array object
		glGenVertexArrays(1, &vertexArrayID);
		glBindVertexArray(vertexArrayID);

		// Create a vertex buffer object to store the vertex data		
		glGenBuffers(1, &vertexBufferID);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
		glBufferData(GL_ARRAY_BUFFER, sizeof(vertex_buffer_data), vertex_buffer_data, GL_STATIC_DRAW);

		// Create a vertex buffer object to store the color data
		glGenBuffers(1, &colorBufferID);
		glBindBuffer(GL_ARRAY_BUFFER, colorBufferID);
		glBufferData(GL_ARRAY_BUFFER, sizeof(color_buffer_data), color_buffer_data, GL_STATIC_DRAW);

        // uv buffer object to store UV data
        glGenBuffers(1, &uvBufferID);
        glBindBuffer(GL_ARRAY_BUFFER, uvBufferID);
        glBufferData(GL_ARRAY_BUFFER, sizeof(uv_buffer_data), uv_buffer_data,
GL_STATIC_DRAW);


		// Create a vertex buffer object to store the vertex normals		
		glGenBuffers(1, &normalBufferID);
		glBindBuffer(GL_ARRAY_BUFFER, normalBufferID);
		glBufferData(GL_ARRAY_BUFFER, sizeof(normal_buffer_data), normal_buffer_data, GL_STATIC_DRAW);

		// Create an index buffer object to store the index data that defines triangle faces
		glGenBuffers(1, &indexBufferID);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(index_buffer_data), index_buffer_data, GL_STATIC_DRAW);

		// Create and compile our GLSL program from the shaders
		programID = getBoxProgram();
		if (programID == 0)
		{
			std::cerr << "Failed to load shaders." << std::endl;
		}

		// Get a handle for our "MVP" uniform
		mvpMatrixID = glGetUniformLocation(programID, "MVP");
		lightPositionID = glGetUniformLocation(programID, "lightPosition");
		lightIntensityID = glGetUniformLocation(programID, "lightIntensity");

        modelMatrixID = glGetUniformLocation(programID, "modelMatrix");
        normalMatrixID = glGetUniformLocation(programID, "normalMatrix");
        lightDirectionID = glGetUniformLocation(programID, "lightDirection");
        lightSpaceMatrixID = glGetUniformLocation(programID, "lightSpaceMatrix");
        shadowMapID = glGetUniformLocation(programID, "shadowMap");

        textureID = getTexture(0);
        textureSamplerID = glGetUniformLocation(programID,"textureSampler");
	}

	//NOTE: AI suggestion - Extended this method to receive the light-space matrix for shadow lookup.
	void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix, const glm::mat4& parentMatrix) {
		//NOTE: AI suggestion - Pass light-space coordinates to the normal fragment shader.
	//	GLint lightSpaceMatrixID = glGetUniformLocation(programID, "lightSpaceMatrix");
	//	glUniformMatrix4fv(lightSpaceMatrixID, 1, GL_FALSE, &lightMatrix[0][0]);

		//NOTE: AI suggestion - The shadow depth texture is sampled from texture unit 0.
	//	glActiveTexture(GL_TEXTURE0);
	//	glBindTexture(GL_TEXTURE_2D, shadowDepthTexture);
	//	GLint shadowMapID = glGetUniformLocation(programID, "shadowMap");
	//	glUniform1i(shadowMapID, 0);
        //render for shadow only when shadowPass = true
        //draws object from its postion buffer and depth shader
        if (shadowPass) {
            glm::mat4 model = glm::mat4(1.0f);
            model = glm::translate(model, position);
            model = glm::rotate(model, glm::radians(rotation),
                                glm::vec3(0.0f, 1.0f, 0.0f));
            model = glm::scale(model, scale);

            glm::mat4 mvp = cameraMatrix * parentMatrix * model;

            glUseProgram(depthProgramID);
            glBindVertexArray(vertexArrayID);
            glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &mvp[0][0]);

            glEnableVertexAttribArray(0);
            glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);
            glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
            glDisableVertexAttribArray(0);
            return;
        }

        glUseProgram(programID);
        glBindVertexArray(vertexArrayID);

		glEnableVertexAttribArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);

		glEnableVertexAttribArray(1);
		glBindBuffer(GL_ARRAY_BUFFER, colorBufferID);
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0);

		glEnableVertexAttribArray(2);
		glBindBuffer(GL_ARRAY_BUFFER, normalBufferID);
		glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 0, 0);

		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);

        // transform model
        glm::mat4 modelMatrix = glm::mat4(1.0f);
        modelMatrix = glm::translate(modelMatrix ,position);
        modelMatrix = glm::rotate(modelMatrix, glm::radians(rotation), glm::vec3(0.0f, 1.0f, 0.0f));
        modelMatrix = glm::scale(modelMatrix, this->scale);

        // Set model-view-projection matrix
		glm::mat4 worldMatrix = parentMatrix * modelMatrix;
        glm::mat4 mvp = cameraMatrix * worldMatrix;
        glm::mat3 normalMatrix =glm::transpose(glm::inverse(glm::mat3(worldMatrix)));

        glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
        glUniformMatrix4fv(modelMatrixID, 1, GL_FALSE, &worldMatrix[0][0]);
        glUniformMatrix3fv(normalMatrixID, 1, GL_FALSE, &normalMatrix[0][0]);

        glUniform3fv(lightPositionID, 1, &lightPosition[0]);
        glUniform3fv(lightIntensityID, 1, &lightIntensity[0]);
        glUniform3fv(lightDirectionID, 1, &lightDirection[0]);

        glUniformMatrix4fv(lightSpaceMatrixID, 1, GL_FALSE, &lightSpaceMatrix[0][0]);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, shadowDepthTexture);
        glUniform1i(shadowMapID, 1);

        glActiveTexture(GL_TEXTURE0);
            

        //enable UV buffer and texture Sampler
        glEnableVertexAttribArray(3);
        glBindBuffer(GL_ARRAY_BUFFER, uvBufferID);
        glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, 0, 0);
        // Set textureSampler to use texture unit 0
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textureID);

        glUniform1i(textureSamplerID, 0);

		// Set model-view-projection matrix
		//glm::mat4 mvp = cameraMatrix;
		//glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);

		// Set light data 
	//	glUniform3fv(lightPositionID, 1, &lightPosition[0]);
	//	glUniform3fv(lightIntensityID, 1, &lightIntensity[0]);

		// Draw the box
		glDrawElements(
			GL_TRIANGLES,      // mode
			36,    			   // number of indices
			GL_UNSIGNED_INT,   // type
			(void*)0           // element array buffer offset
		);

		glDisableVertexAttribArray(0);
		glDisableVertexAttribArray(1);
		glDisableVertexAttribArray(2);
        glDisableVertexAttribArray(3);
	}


	//NOTE: AI suggestion - Render this object's positions using the depth-only shader.
	// Only attribute 0 (vertex position) is needed for the shadow-map pass.
	//void renderDepth(GLuint depthProgram, const glm::mat4& lightMatrix) {
	//	glUseProgram(depthProgram);
	//	GLint lightMatrixID = glGetUniformLocation(depthProgram, "lightSpaceMatrix");
	//	glUniformMatrix4fv(lightMatrixID, 1, GL_FALSE, &lightMatrix[0][0]);

	//	glBindVertexArray(vertexArrayID);
	//	glEnableVertexAttribArray(0);
	//	glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
	//	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);
	//	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);

	//	glDrawElements(GL_TRIANGLES, 30, GL_UNSIGNED_INT, (void*)0);
	//	glDisableVertexAttribArray(0);
	//}

	void cleanup() {
		glDeleteBuffers(1, &vertexBufferID);
		glDeleteBuffers(1, &colorBufferID);
		glDeleteBuffers(1, &indexBufferID);
		glDeleteBuffers(1, &normalBufferID);
		glDeleteVertexArrays(1, &vertexArrayID);
        glDeleteBuffers(1, &uvBufferID);
	}
};

struct Floor {

    glm::vec3 position;
    glm::vec3 scale;
    float rotation;

	// Refer to original Cornell Box data 
	// from https://www.graphics.cornell.edu/online/box/data.html
    
    //Creates walls for all sides except front, giving user a clear view inside
	GLfloat vertex_buffer_data[72] = {

		// Front face
		-1.0f, -20.0f, 1.0f, 
		1.0f, -20.0f, 1.0f, 
		1.0f, 1.0f, 1.0f, 
		-1.0f, 1.0f, 1.0f, 
		
		// Back face 
		1.0f, -20.0f, -1.0f, 
		-1.0f, -20.0f, -1.0f, 
		-1.0f, 1.0f, -1.0f, 
		1.0f, 1.0f, -1.0f,
		
		// Left face
		-1.0f, -20.0f, -1.0f, 
		-1.0f, -20.0f, 1.0f, 
		-1.0f, 1.0f, 1.0f, 
		-1.0f, 1.0f, -1.0f, 

		// Right face 
		1.0f, -20.0f, 1.0f, 
		1.0f, -20.0f, -1.0f, 
		1.0f, 1.0f, -1.0f, 
		1.0f, 1.0f, 1.0f,

		// Top face
		-1.0f, 1.0f, 1.0f, 
		1.0f, 1.0f, 1.0f, 
		1.0f, 1.0f, -1.0f, 
		-1.0f, 1.0f, -1.0f, 

		// Bottom face
		-1.0f, -20.0f, -1.0f, 
		1.0f, -20.0f, -1.0f, 
		1.0f, -20.0f, 1.0f, 
		-1.0f, -20.0f, 1.0f 
	};

	// TODO: set vertex normals properly
	GLfloat normal_buffer_data[72] = {

        // front 
		0.0, 0.0, 1.0,   
		0.0, 0.0, 1.0,
		0.0, 0.0, 1.0,
		0.0, 0.0, 1.0,

        // Back wall 
		0.0, 0.0, -1.0,   
		0.0, 0.0, -1.0,
		0.0, 0.0, -1.0,
		0.0, 0.0, -1.0,

        // left
		-1.0, 0.0, 0.0,   
		-1.0, 0.0, 0.0,
		-1.0, 0.0, 0.0,
		-1.0, 0.0, 0.0,

        // Right wall 
		1.0, 0.0, 0.0,   
		1.0, 0.0, 0.0,
		1.0, 0.0, 0.0,
		1.0, 0.0, 0.0,

		// ceiling
		0.0, 1.0, 0.0,   
		0.0, 1.0, 0.0,
		0.0, 1.0, 0.0,
		0.0, 1.0, 0.0,

        // floor
        0.0, -1.0, 0.0,   
		0.0, -1.0, 0.0,
		0.0, -1.0, 0.0,
		0.0, -1.0, 0.0
    };

	GLfloat color_buffer_data[72] = {
		// front
		1.0f, 1.0f, 0.0f,
		1.0f, 1.0f, 0.0f,
		1.0f, 1.0f, 0.0f,
		1.0f, 1.0f, 0.0f,

		// back
		1.0f, 0.0f, 0.0f,
		1.0f, 0.0f, 0.0f,
		1.0f, 0.0f, 0.0f,
		1.0f, 0.0f, 0.0f,

		// Left 
		0.0f, 1.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		0.0f, 1.0f, 0.0f,

		// Right 
		1.0f, 1.0f, 1.0f,
		1.0f, 1.0f, 1.0f,
		1.0f, 1.0f, 1.0f,
		1.0f, 1.0f, 1.0f,

		// top
		0.0f, 1.0f, 1.0f,
		0.0f, 1.0f, 1.0f,
		0.0f, 1.0f, 1.0f,
		0.0f, 1.0f, 1.0f,
        
        // bottom
		1.0f, 0.0f, 1.0f,
		1.0f, 0.0f, 1.0f,
		1.0f, 0.0f, 1.0f,
		1.0f, 0.0f, 1.0f
	};

	GLuint index_buffer_data[36] = {
		0, 1, 2, 	
		0, 2, 3, 
		
		4, 5, 6, 
		4, 6, 7, 

		8, 9, 10, 
		8, 10, 11, 

		12, 13, 14, 
		12, 14, 15, 

		16, 17, 18, 
		16, 18, 19,

        20, 21, 22, 
		20, 22, 23 
	};

    GLfloat uv_buffer_data[48]
    {
        // Front = none
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
        // Back - none
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
        // Left - none
        0.0f, 0.0f,
        0.0f, 0.0f,
        1.0f, 0.0f,
        0.0f, 0.0f,
        // Right -none
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
        // Top 
        0.0f, 1.0f,
        1.0f, 1.0f,
        1.0f, 0.0f,
        0.0f, 0.0f,
        // Bottom - we do not want texture the bottom
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
        0.0f, 0.0f,
    };

	// OpenGL buffers
	GLuint vertexArrayID; 
	GLuint vertexBufferID; 
	GLuint indexBufferID; 
	GLuint colorBufferID;
	GLuint normalBufferID;
    
	GLuint uvBufferID;
	GLuint textureID;

	// Shader variable IDs
	GLuint mvpMatrixID;
	GLuint lightPositionID;
	GLuint lightIntensityID;
	GLuint programID;

	GLuint textureSamplerID;

    //light
    GLuint modelMatrixID;
    GLuint normalMatrixID;
    GLuint lightDirectionID;

    GLuint lightSpaceMatrixID;
    GLuint shadowMapID;

	void initialize(glm::vec3 position, glm::vec3 scale, float rotation) {

        this->position = position;
        this->rotation = rotation;
        this->scale = scale;


		// Create a vertex array object
		glGenVertexArrays(1, &vertexArrayID);
		glBindVertexArray(vertexArrayID);

		// Create a vertex buffer object to store the vertex data		
		glGenBuffers(1, &vertexBufferID);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
		glBufferData(GL_ARRAY_BUFFER, sizeof(vertex_buffer_data), vertex_buffer_data, GL_STATIC_DRAW);

		// Create a vertex buffer object to store the color data
		glGenBuffers(1, &colorBufferID);
		glBindBuffer(GL_ARRAY_BUFFER, colorBufferID);
		glBufferData(GL_ARRAY_BUFFER, sizeof(color_buffer_data), color_buffer_data, GL_STATIC_DRAW);

		// Create a vertex buffer object to store the vertex normals		
		glGenBuffers(1, &normalBufferID);
		glBindBuffer(GL_ARRAY_BUFFER, normalBufferID);
		glBufferData(GL_ARRAY_BUFFER, sizeof(normal_buffer_data), normal_buffer_data, GL_STATIC_DRAW);

		// Create an index buffer object to store the index data that defines triangle faces
		glGenBuffers(1, &indexBufferID);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(index_buffer_data), index_buffer_data, GL_STATIC_DRAW);

        // uv buffer object to store UV data
        glGenBuffers(1, &uvBufferID);
        glBindBuffer(GL_ARRAY_BUFFER, uvBufferID);
        glBufferData(GL_ARRAY_BUFFER, sizeof(uv_buffer_data), uv_buffer_data,
GL_STATIC_DRAW);

		// Create and compile our GLSL program from the shaders
		programID = getBoxProgram();
		if (programID == 0)
		{
			std::cerr << "Failed to load shaders." << std::endl;
		}

		// Get a handle for our "MVP" uniform
		mvpMatrixID = glGetUniformLocation(programID, "MVP");
		lightPositionID = glGetUniformLocation(programID, "lightPosition");
		lightIntensityID = glGetUniformLocation(programID, "lightIntensity");

        modelMatrixID = glGetUniformLocation(programID, "modelMatrix");
        normalMatrixID = glGetUniformLocation(programID, "normalMatrix");
        lightDirectionID = glGetUniformLocation(programID, "lightDirection");

        lightSpaceMatrixID = glGetUniformLocation(programID, "lightSpaceMatrix");
        shadowMapID = glGetUniformLocation(programID, "shadowMap");

        textureID = getTexture(1);
        textureSamplerID = glGetUniformLocation(programID,"textureSampler");
	}

	//NOTE: AI suggestion - Extended this method to receive the light-space matrix for shadow lookup.
	void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix, const glm::mat4& parentMatrix) {

        //render for shadow only when shadowPass = true
        //draws object from its postion buffer and depth shader
        if (shadowPass) {
            glm::mat4 model = glm::mat4(1.0f);
            model = glm::translate(model, position);
            model = glm::rotate(model, glm::radians(rotation),
                                glm::vec3(0.0f, 1.0f, 0.0f));
            model = glm::scale(model, scale);

            glm::mat4 mvp = cameraMatrix * parentMatrix * model;

            glUseProgram(depthProgramID);
            glBindVertexArray(vertexArrayID);
            glUniformMatrix4fv(depthMvpMatrixID, 1, GL_FALSE, &mvp[0][0]);

            glEnableVertexAttribArray(0);
            glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);
            glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
            glDisableVertexAttribArray(0);
            return;
        }

		glUseProgram(programID);
		glBindVertexArray(vertexArrayID);

        // transform model
        glm::mat4 modelMatrix = glm::mat4(1.0f);
        modelMatrix = glm::translate(modelMatrix ,position);
        modelMatrix = glm::rotate(modelMatrix, glm::radians(rotation), glm::vec3(0.0f, 1.0f, 0.0f));
        modelMatrix = glm::scale(modelMatrix, this->scale);

        //world matrix
        glm::mat4 worldMatrix = parentMatrix*modelMatrix;

        // Set model-view-projection matrix
		glm::mat4 mvp = cameraMatrix * worldMatrix;

        glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(worldMatrix)));

        glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);
        glUniformMatrix4fv(modelMatrixID, 1, GL_FALSE, &worldMatrix[0][0]);
        glUniformMatrix3fv(normalMatrixID, 1, GL_FALSE, &normalMatrix[0][0]);

        glUniform3fv(lightPositionID, 1, &lightPosition[0]);
        glUniform3fv(lightIntensityID, 1, &lightIntensity[0]);
        glUniform3fv(lightDirectionID, 1, &lightDirection[0]);

        glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);

		//NOTE: AI suggestion - Pass light-space coordinates to the normal fragment shader.
	//	GLint lightSpaceMatrixID = glGetUniformLocation(programID, "lightSpaceMatrix");
	//	glUniformMatrix4fv(lightSpaceMatrixID, 1, GL_FALSE, &lightMatrix[0][0]);

		//NOTE: AI suggestion - The shadow depth texture is sampled from texture unit 0.
	//	glActiveTexture(GL_TEXTURE0);
	//	glBindTexture(GL_TEXTURE_2D, shadowDepthTexture);
	//	GLint shadowMapID = glGetUniformLocation(programID, "shadowMap");
	//	glUniform1i(shadowMapID, 0);

		glEnableVertexAttribArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);

		glEnableVertexAttribArray(1);
		glBindBuffer(GL_ARRAY_BUFFER, colorBufferID);
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0);

		glEnableVertexAttribArray(2);
		glBindBuffer(GL_ARRAY_BUFFER, normalBufferID);
		glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 0, 0);

		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);

        glUniformMatrix4fv(lightSpaceMatrixID, 1, GL_FALSE, &lightSpaceMatrix[0][0]);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, shadowDepthTexture);
        glUniform1i(shadowMapID, 1);

        glActiveTexture(GL_TEXTURE0);

        //enable UV buffer and texture Sampler
        glEnableVertexAttribArray(3);
        glBindBuffer(GL_ARRAY_BUFFER, uvBufferID);
        glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, 0, 0);
        // Set textureSampler to use texture unit 0
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textureID);

        glUniform1i(textureSamplerID, 0);

		glDrawElements(
			GL_TRIANGLES,      // mode
			36,    			   // number of indices
			GL_UNSIGNED_INT,   // type
			(void*)0           // element array buffer offset
		);

		glDisableVertexAttribArray(0);
		glDisableVertexAttribArray(1);
		glDisableVertexAttribArray(2);
        glDisableVertexAttribArray(3);
	}


	//NOTE: AI suggestion - Render this object's positions using the depth-only shader.
	// Only attribute 0 (vertex position) is needed for the shadow-map pass.
	//void renderDepth(GLuint depthProgram, const glm::mat4& lightMatrix) {
	//	glUseProgram(depthProgram);
	//	GLint lightMatrixID = glGetUniformLocation(depthProgram, "lightSpaceMatrix");
	//	glUniformMatrix4fv(lightMatrixID, 1, GL_FALSE, &lightMatrix[0][0]);

	//	glBindVertexArray(vertexArrayID);
	//	glEnableVertexAttribArray(0);
	//	glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
	//	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);
	//	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);

	//	glDrawElements(GL_TRIANGLES, 30, GL_UNSIGNED_INT, (void*)0);
	//	glDisableVertexAttribArray(0);
	//}

	void cleanup() {
		glDeleteBuffers(1, &vertexBufferID);
		glDeleteBuffers(1, &colorBufferID);
		glDeleteBuffers(1, &indexBufferID);
		glDeleteBuffers(1, &normalBufferID);
		glDeleteVertexArrays(1, &vertexArrayID);
        glDeleteBuffers(1, &uvBufferID);
	}
};  


//shadow map outside of objects as all share shadowmap
void initializeShadowMap()
{
    // Create a shadowmap buffer  
	glGenFramebuffers(1, &shadowFBO);

	// Create a depth texture buffer object to store		
	glGenTextures(1, &shadowDepthTexture);
	glBindTexture(GL_TEXTURE_2D, shadowDepthTexture);
    
    // Allocate storage for the depth texture
    glTexImage2D(GL_TEXTURE_2D,         //type of texture (2D)
                0,                      //Mipmap level
                GL_DEPTH_COMPONENT24,   //Internal storage format
                SHADOW_WIDTH,           //tex width
                SHADOW_HEIGHT,          //tex height
                0,                      //border (must be 0)
                GL_DEPTH_COMPONENT,     //type of pixel data
                GL_FLOAT,               //data type
                nullptr);               //initial pixel data

	//configuer texture filtering
    glTexParameteri(GL_TEXTURE_2D,          //type being configured
                    GL_TEXTURE_MIN_FILTER,  //controls filtering when texture appears smaller on screen
                    GL_NEAREST);            //selects value based on nearest texture pixel
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); //same but for when appears larger on screen

    //configure texture wrapping
    //sample border color
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER); //horizontal axis
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER); //vertical axis
    
    //helps prevent those outside shadowmap from creating shadows incorrectly
    float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };       //white with full opacity
    glTexParameterfv(   //sets texture paramter with floating vals
        GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor //sets border color to vals
    );

    //bind shadow buffer
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);

    // Attach the depth texture to the framebuffer
    glFramebufferTexture2D(
        GL_FRAMEBUFFER,         //destination frameBuffer
        GL_DEPTH_ATTACHMENT,    //connects to frameBuffer's depth attachtment'
        GL_TEXTURE_2D,          //says its 2D
        shadowDepthTexture,     //data that is being attatched
        0                       //mipmap 0
    );

    // No colour buffer is needed
    // ShadowMap does not neeed colour. only depth
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);

    // Check that the framebuffer was created successfully
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER)
        != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "Shadow framebuffer is incomplete!"
                  << std::endl;
    }
    else
    {
        std::cout << "Shadow framebuffer created successfully!"
                  << std::endl;
    }

    // Return to the normal screen framebuffer
    glBindFramebuffer(GL_FRAMEBUFFER, 0); 
    // 2 frame buffers
    // 0 = renders cornell box
    // 1 = renders depth from light POV
    // ensures that intended framebuffer is altered/used.
}

//void renderShadowMap(
//    CornellBox& b,
//    ShortBox& sb,
//    TallBox& tb)
//{
    //NOTE: AI suggestion - First pass: render the scene from the light's point of view.
//    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
//    glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);

//    glEnable(GL_DEPTH_TEST);
//    glClear(GL_DEPTH_BUFFER_BIT);

    //NOTE: AI suggestion - Disable face culling for this depth pass so both sides of
    // the open Cornell-box geometry can contribute to the shadow map.
//    glDisable(GL_CULL_FACE);

//    b.renderDepth(depthProgramID, lightSpaceMatrix);
//    sb.renderDepth(depthProgramID, lightSpaceMatrix);
//    tb.renderDepth(depthProgramID, lightSpaceMatrix);

//    glEnable(GL_CULL_FACE);

//    glBindFramebuffer(GL_FRAMEBUFFER, 0);
//    glViewport(0, 0, windowWidth, windowHeight);
//}

struct Module1 {
    glm::vec3 position;
    float rotation;
    
    Floor floor;
    Wall wall;

    void initialize(glm::vec3 position, float rotation)
    {
        this->position = position;
        this->rotation = rotation;

        floor.initialize(position, glm::vec3(SCALE, 1, SCALE), 0);
        wall.initialize(position+glm::vec3(0.0f, SCALE, -SCALE), glm::vec3(SCALE, SCALE, 1), 0);
    }

    void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix, const glm::mat4& parentMatrix)
    {
        glm::mat4 moduleMatrix = glm::mat4(1.0f);
        moduleMatrix = glm::translate(moduleMatrix, position);
        moduleMatrix = glm::rotate(moduleMatrix, glm::radians(rotation), glm::vec3(0.0f, 1.0f, 0.0f));

        moduleMatrix = glm::translate(moduleMatrix, -position);

        glm::mat4 combinedMatrix = parentMatrix * moduleMatrix;

        floor.render(cameraMatrix, lightMatrix, combinedMatrix);
        wall.render(cameraMatrix, lightMatrix, combinedMatrix);
    }
    void cleanup()
    {
        floor.cleanup();
        wall.cleanup();
    }  
};

struct Module2 {
    glm::vec3 position;
    float rotation;
    
    Floor floor;
    Wall wall1;
    Wall wall2;

    void initialize(glm::vec3 position, float rotation)
    {
        this->position = position;
        this->rotation = rotation;

        floor.initialize(position, glm::vec3(SCALE, 1, SCALE), 0);
        wall1.initialize(position+glm::vec3(0.0f, SCALE, SCALE+21), glm::vec3(SCALE, SCALE, 1), 0);
        wall2.initialize(position+glm::vec3(0.0f, SCALE, -SCALE), glm::vec3(SCALE, SCALE, 1), 0);
    }

    void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix, const glm::mat4& parentMatrix)
    {
        glm::mat4 moduleMatrix = glm::mat4(1.0f);
        moduleMatrix = glm::translate(moduleMatrix, position);
        moduleMatrix = glm::rotate(moduleMatrix, glm::radians(rotation), glm::vec3(0.0f, 1.0f, 0.0f));

        moduleMatrix = glm::translate(moduleMatrix, -position);

        glm::mat4 combinedMatrix = parentMatrix * moduleMatrix;

        floor.render(cameraMatrix, lightMatrix, combinedMatrix);
        wall1.render(cameraMatrix, lightMatrix, combinedMatrix);
        wall2.render(cameraMatrix, lightMatrix, combinedMatrix);
    }
    void cleanup()
    {
        floor.cleanup();
        wall1.cleanup();
        wall2.cleanup();
    }  
};

struct Module3 {
    glm::vec3 position;
    float rotation;
    
    Floor floor;
    Wall wall1;
    Wall wall2;

    void initialize(glm::vec3 position, float rotation)
    {
        this->position = position;
        this->rotation = rotation;

        floor.initialize(position, glm::vec3(SCALE, 1, SCALE), 0);
        wall1.initialize(position+glm::vec3(0.0f, SCALE, SCALE+21), glm::vec3(SCALE, SCALE, 1), 0);
        wall2.initialize(position+glm::vec3(SCALE+21, SCALE, 0.0f), glm::vec3(SCALE, SCALE, 1), 90 + 0);
    }

    void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix, const glm::mat4& parentMatrix)
    {
        glm::mat4 moduleMatrix = glm::mat4(1.0f);
        moduleMatrix = glm::translate(moduleMatrix, position);
        moduleMatrix = glm::rotate(moduleMatrix, glm::radians(rotation), glm::vec3(0.0f, 1.0f, 0.0f));

        moduleMatrix = glm::translate(moduleMatrix, -position);

        glm::mat4 combinedMatrix = parentMatrix * moduleMatrix;

        floor.render(cameraMatrix, lightMatrix, combinedMatrix);
        wall1.render(cameraMatrix, lightMatrix, combinedMatrix);
        wall2.render(cameraMatrix, lightMatrix, combinedMatrix);
    }
    void cleanup()
    {
        floor.cleanup();
        wall1.cleanup();
        wall2.cleanup();
    }  
};

struct Module4 {
    glm::vec3 position;
    float rotation;
    
    Floor floor;
    Wall wall1;
    Wall wall2;
    Wall wall3;

    void initialize(glm::vec3 position, float rotation)
    {
        this->position = position;
        this->rotation = rotation;

        floor.initialize(position, glm::vec3(SCALE, 1, SCALE), 0);
        wall1.initialize(position+glm::vec3(0.0f, SCALE, SCALE+21), glm::vec3(SCALE, SCALE, 1), 0);
        wall2.initialize(position+glm::vec3(0.0f, SCALE, -SCALE), glm::vec3(SCALE, SCALE, 1), 0);
        wall3.initialize(position+glm::vec3(SCALE+21, SCALE, 0.0f), glm::vec3(SCALE, SCALE, 1), 90 + 0);
    }

    void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix, const glm::mat4& parentMatrix)
    {
        glm::mat4 moduleMatrix = glm::mat4(1.0f);
        moduleMatrix = glm::translate(moduleMatrix, position);
        moduleMatrix = glm::rotate(moduleMatrix, glm::radians(rotation), glm::vec3(0.0f, 1.0f, 0.0f));

        moduleMatrix = glm::translate(moduleMatrix, -position);

        glm::mat4 combinedMatrix = parentMatrix * moduleMatrix;

        floor.render(cameraMatrix, lightMatrix, combinedMatrix);
        wall1.render(cameraMatrix, lightMatrix, combinedMatrix);
        wall2.render(cameraMatrix, lightMatrix, combinedMatrix);
        wall3.render(cameraMatrix, lightMatrix, combinedMatrix);
    }
    void cleanup()
    {
        floor.cleanup();
        wall1.cleanup();
        wall2.cleanup();
        wall3.cleanup();
    }  
};

struct Module5 {
    glm::vec3 position;
    float rotation;
    
    Floor floor;

    void initialize(glm::vec3 position, float rotation)
    {
        this->position = position;
        this->rotation = rotation;

        floor.initialize(position, glm::vec3(SCALE, 1, SCALE), 0);

    }

    void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix, const glm::mat4& parentMatrix)
    {
        glm::mat4 moduleMatrix = glm::mat4(1.0f);
        moduleMatrix = glm::translate(moduleMatrix, position);
        moduleMatrix = glm::rotate(moduleMatrix, glm::radians(rotation), glm::vec3(0.0f, 1.0f, 0.0f));

        moduleMatrix = glm::translate(moduleMatrix, -position);

        glm::mat4 combinedMatrix = parentMatrix * moduleMatrix;

        floor.render(cameraMatrix, lightMatrix, combinedMatrix);
    }
    void cleanup()
    {
        floor.cleanup();
    }  
};

//AI suggestion ------
enum class ModuleType {
    Module1,
    Module2,
    Module3,
    Module4,
    Module5
};

struct ModuleConfig {
    ModuleType type;
    glm::vec3 offset;
    float rotation;
};
//---------------------

struct Room1 {
    glm::vec3 position;
    float rotation;
    
    //AI suggestion. mixed array full of the structs of all modules
    std::vector<std::variant<Module1, Module2, Module3, Module4, Module5>> modules;

    void initialize(glm::vec3 position, float rotation)
    {
        this->position = position;
        this->rotation = rotation;
//AI-------------------------------------------------------
        ModuleConfig roomLayout[] = {
            //row1
            {ModuleType::Module3, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*2), 0},
            {ModuleType::Module3, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*2), 270},
            {ModuleType::Module2, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*2), 90},
            //row2
            {ModuleType::Module3, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*1), 90},
            {ModuleType::Module5, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*1), 0},
            {ModuleType::Module1, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*1), 90},
            //row3
            {ModuleType::Module1, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*0), 270},
            {ModuleType::Module2, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*0), 90},
            {ModuleType::Module3, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*0), 90},
            {ModuleType::Module2, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*0), 0},
            {ModuleType::Module2, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*0), 0},
            //row4
            {ModuleType::Module4, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*(-1)), 0},
            {ModuleType::Module1, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*(-1)), 0},
            {ModuleType::Module1, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*(-1)), 180},
            {ModuleType::Module4, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*(-1)), 180},
            //row5
            {ModuleType::Module2, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*(-2)), 90}
        };

        //make space for module
        modules.reserve(std::size(roomLayout));

        
        // Go through every entry in the layout
        for (const ModuleConfig& config : roomLayout)
        {
            // Create the correct module type
            switch (config.type)
            {
                case ModuleType::Module1:
                    modules.emplace_back(Module1{});
                    break;

                case ModuleType::Module2:
                    modules.emplace_back(Module2{});
                    break;

                case ModuleType::Module3:
                    modules.emplace_back(Module3{});
                    break;

                case ModuleType::Module4:
                    modules.emplace_back(Module4{});
                    break;
                
                case ModuleType::Module5:
                    modules.emplace_back(Module5{});
                    break;
            }

        // Initialise the module we just created
            std::visit([&](auto& module) {
                module.initialize(
                    position + config.offset,
                    config.rotation
                );
            }, modules.back());
        }
//------------------------------------------------------
    }

    void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix, const glm::mat4& parentMatrix)
    {
        // Create the room's transformation matrix
        glm::mat4 roomMatrix = glm::mat4(1.0f);
        roomMatrix = glm::translate(roomMatrix, position);
        roomMatrix = glm::rotate(roomMatrix, glm::radians(rotation), glm::vec3(0.0f, 1.0f, 0.0f));

        roomMatrix = glm::translate(roomMatrix, -position);

        glm::mat4 combinedMatrix = parentMatrix * roomMatrix;

        // Render every module
        for (auto& module : modules)
        {
            std::visit([&](auto& currentModule) {
                currentModule.render(cameraMatrix, lightMatrix, combinedMatrix);
            }, module);
        }
    }
    void cleanup()
    {
        for (auto& module : modules)
        {
            std::visit([](auto& currentModule) {
                currentModule.cleanup();
            }, module);
        }
    }  
};

struct Room2 {
    glm::vec3 position;
    float rotation;
    
    //AI suggestion. mixed array full of the structs of all modules
    std::vector<std::variant<Module1, Module2, Module3, Module4, Module5>> modules;

    void initialize(glm::vec3 position, float rotation)
    {
        this->position = position;
        this->rotation = rotation;
//AI-------------------------------------------------------
        ModuleConfig roomLayout[] = {
            //row1
            {ModuleType::Module3, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*2), 0},
            {ModuleType::Module2, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*2), 0},
            {ModuleType::Module3, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*2), 180},
            {ModuleType::Module3, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*2), 0},
            {ModuleType::Module3, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*2), 270},
            //row2
            {ModuleType::Module2, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*1), 90},
            {ModuleType::Module5, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*1), 0},
            {ModuleType::Module5, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*1), 90},
            {ModuleType::Module2, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*1), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*1), 90},
            //row3
            {ModuleType::Module1, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*0), 0},
            {ModuleType::Module5, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*0), 90},
            {ModuleType::Module5, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*0), 0},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*0), 90},
            {ModuleType::Module5, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*0), 0},
            //row4
            {ModuleType::Module1, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*(-1)), 270},
            {ModuleType::Module1, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*(-1)), 0},
            {ModuleType::Module1, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*(-1)), 0},
            {ModuleType::Module3, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*(-1)), 180},
            {ModuleType::Module3, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*(-1)), 180},
            //row5
            {ModuleType::Module3, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*(-2)), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*(-2)), 0},
            {ModuleType::Module5, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*(-2)), 0},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*(-2)), 0},
            {ModuleType::Module3, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*(-2)), 180}
        };

        //make space for module
        modules.reserve(std::size(roomLayout));

        
        // Go through every entry in the layout
        for (const ModuleConfig& config : roomLayout)
        {
            // Create the correct module type
            switch (config.type)
            {
                case ModuleType::Module1:
                    modules.emplace_back(Module1{});
                    break;

                case ModuleType::Module2:
                    modules.emplace_back(Module2{});
                    break;

                case ModuleType::Module3:
                    modules.emplace_back(Module3{});
                    break;

                case ModuleType::Module4:
                    modules.emplace_back(Module4{});
                    break;
                
                case ModuleType::Module5:
                    modules.emplace_back(Module5{});
                    break;
            }

        // Initialise the module we just created
            std::visit([&](auto& module) {
                module.initialize(
                    position + config.offset,
                    config.rotation
                );
            }, modules.back());
        }
//------------------------------------------------------
    }
    void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix, const glm::mat4& parentMatrix)
    {
        // Create the room's transformation matrix
        glm::mat4 roomMatrix = glm::mat4(1.0f);
        roomMatrix = glm::translate(roomMatrix, position);
        roomMatrix = glm::rotate(roomMatrix, glm::radians(rotation), glm::vec3(0.0f, 1.0f, 0.0f));

        roomMatrix = glm::translate(roomMatrix, -position);

        glm::mat4 combinedMatrix = parentMatrix * roomMatrix;

        // Render every module
        for (auto& module : modules)
        {
            std::visit([&](auto& currentModule) {
                currentModule.render(cameraMatrix, lightMatrix, combinedMatrix);
            }, module);
        }
    }
    void cleanup()
    {
        for (auto& module : modules)
        {
            std::visit([](auto& currentModule) {
                currentModule.cleanup();
            }, module);
        }
    }  
};

struct Room3 {
    glm::vec3 position;
    float rotation;
    
    //AI suggestion. mixed array full of the structs of all modules
    std::vector<std::variant<Module1, Module2, Module3, Module4, Module5>> modules;

    void initialize(glm::vec3 position, float rotation)
    {
        this->position = position;
        this->rotation = rotation;
//AI-------------------------------------------------------
        ModuleConfig roomLayout[] = {
            //row1
            {ModuleType::Module3, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*2), 0},
            {ModuleType::Module2, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*2), 0},
            {ModuleType::Module3, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*2), 180},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*2), 180},
            {ModuleType::Module3, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*2), 270},
            //row2
            {ModuleType::Module3, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*1), 90},
            {ModuleType::Module5, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*1), 0},
            {ModuleType::Module5, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*1), 0},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*1), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*1), 90},
            //row3
            {ModuleType::Module1, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*0), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*0), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*0), 90},
            {ModuleType::Module3, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*0), 270},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*0), 180},
            //row4
            {ModuleType::Module2, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*(-1)), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*(-1)), 90},
            {ModuleType::Module5, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*(-1)), 0},
            {ModuleType::Module5, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*(-1)), 0},
            {ModuleType::Module2, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*(-1)), 90},
            //row5
            {ModuleType::Module3, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*(-2)), 90},
            {ModuleType::Module3, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*(-2)), 180},
            {ModuleType::Module1, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*(-2)), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*(-2)), 0},
            {ModuleType::Module3, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*(-2)), 180}
        };

        //make space for module
        modules.reserve(std::size(roomLayout));

        
        // Go through every entry in the layout
        for (const ModuleConfig& config : roomLayout)
        {
            // Create the correct module type
            switch (config.type)
            {
                case ModuleType::Module1:
                    modules.emplace_back(Module1{});
                    break;

                case ModuleType::Module2:
                    modules.emplace_back(Module2{});
                    break;

                case ModuleType::Module3:
                    modules.emplace_back(Module3{});
                    break;

                case ModuleType::Module4:
                    modules.emplace_back(Module4{});
                    break;
                
                case ModuleType::Module5:
                    modules.emplace_back(Module5{});
                    break;
            }

        // Initialise the module we just created
            std::visit([&](auto& module) {
                module.initialize(
                    position + config.offset,
                    config.rotation
                );
            }, modules.back());
        }
//------------------------------------------------------
    }

    void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix, const glm::mat4& parentMatrix)
    {
        // Create the room's transformation matrix
        glm::mat4 roomMatrix = glm::mat4(1.0f);
        roomMatrix = glm::translate(roomMatrix, position);
        roomMatrix = glm::rotate(roomMatrix, glm::radians(rotation), glm::vec3(0.0f, 1.0f, 0.0f));

        roomMatrix = glm::translate(roomMatrix, -position);

        glm::mat4 combinedMatrix = parentMatrix * roomMatrix;

        // Render every module
        for (auto& module : modules)
        {
            std::visit([&](auto& currentModule) {
                currentModule.render(cameraMatrix, lightMatrix, combinedMatrix);
            }, module);
        }
    }
    void cleanup()
    {
        for (auto& module : modules)
        {
            std::visit([](auto& currentModule) {
                currentModule.cleanup();
            }, module);
        }
    }  
};

struct Room4 {
    glm::vec3 position;
    float rotation;
    
    //AI suggestion. mixed array full of the structs of all modules
    std::vector<std::variant<Module1, Module2, Module3, Module4, Module5>> modules;

    void initialize(glm::vec3 position, float rotation)
    {
        this->position = position;
        this->rotation = rotation;
//AI-------------------------------------------------------
        ModuleConfig roomLayout[] = {
            //row1
            {ModuleType::Module3, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*2), 0},
            {ModuleType::Module2, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*2), 0},
            {ModuleType::Module1, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*2), 0},
            {ModuleType::Module2, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*2), 0},
            {ModuleType::Module3, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*2), 270},
            //row2
            {ModuleType::Module3, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*1), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*1), 90},
            {ModuleType::Module5, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*1), 0},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*1), 0},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*1), 90},
            //row3
            {ModuleType::Module1, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*0), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*0), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*0), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*0), 90},
            {ModuleType::Module5, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*0), 0},
            //row4
            {ModuleType::Module2, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*(-1)), 90},
            {ModuleType::Module3, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*(-1)), 180},
            {ModuleType::Module1, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*(-1)), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*(-1)), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*(-1)), 90},
            //row5
            {ModuleType::Module3, glm::vec3((SCALE*2)*2, 0, (SCALE*2)*(-2)), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*1, 0, (SCALE*2)*(-2)), 0},
            {ModuleType::Module1, glm::vec3((SCALE*2)*0, 0, (SCALE*2)*(-2)), 90},
            {ModuleType::Module1, glm::vec3((SCALE*2)*(-1), 0, (SCALE*2)*(-2)), 0},
            {ModuleType::Module3, glm::vec3((SCALE*2)*(-2), 0, (SCALE*2)*(-2)), 180}
        };

        //make space for module
        modules.reserve(std::size(roomLayout));

        
        // Go through every entry in the layout
        for (const ModuleConfig& config : roomLayout)
        {
            // Create the correct module type
            switch (config.type)
            {
                case ModuleType::Module1:
                    modules.emplace_back(Module1{});
                    break;

                case ModuleType::Module2:
                    modules.emplace_back(Module2{});
                    break;

                case ModuleType::Module3:
                    modules.emplace_back(Module3{});
                    break;

                case ModuleType::Module4:
                    modules.emplace_back(Module4{});
                    break;
                
                case ModuleType::Module5:
                    modules.emplace_back(Module5{});
                    break;
            }

        // Initialise the module we just created
            std::visit([&](auto& module) {
                module.initialize(
                    position + config.offset,
                    config.rotation
                );
            }, modules.back());
        }
//------------------------------------------------------
    }

    void render(glm::mat4 cameraMatrix, const glm::mat4& lightMatrix, const glm::mat4& parentMatrix)
    {
        // Create the room's transformation matrix
        glm::mat4 roomMatrix = glm::mat4(1.0f);
        roomMatrix = glm::translate(roomMatrix, position);
        roomMatrix = glm::rotate(roomMatrix, glm::radians(rotation), glm::vec3(0.0f, 1.0f, 0.0f));

        roomMatrix = glm::translate(roomMatrix, -position);

        glm::mat4 combinedMatrix = parentMatrix * roomMatrix;

        // Render every module
        for (auto& module : modules)
        {
            std::visit([&](auto& currentModule) {
                currentModule.render(cameraMatrix, lightMatrix, combinedMatrix);
            }, module);
        }
    }
    void cleanup()
    {
        for (auto& module : modules)
        {
            std::visit([](auto& currentModule) {
                currentModule.cleanup();
            }, module);
        }
    }  
};

enum class RoomType {
    Room1,
    Room2,
    Room3,
    Room4
};

struct RoomConfig {
    RoomType type;
    glm::vec3 offset;
    float rotation;
};




    int checkPos(glm::vec3 characterPos, glm::vec3 parentRoom)
{
    const float halfRoom = SCALE * 2 * 2.5f;
    if (characterPos.x > parentRoom.x + halfRoom) return 1;
    if (characterPos.x < parentRoom.x - halfRoom) return 2;
    if (characterPos.z > parentRoom.z + halfRoom) return 3;
    if (characterPos.z < parentRoom.z - halfRoom) return 4;
    return -1;
}

//replace old room with new randomised room
static void replaceRoom(
    std::vector<std::variant<Room1, Room2, Room3, Room4>>& rooms, std::size_t index, const glm::vec3& parentRoomPosition, std::mt19937& rng, std::uniform_int_distribution<int>& dist)
{
    std::visit([](auto& room) {
        room.cleanup();
    }, rooms[index]);

    
    int number = dist(rng);
    switch (number) {
        case 1: rooms[index].emplace<Room1>(); break;
        case 2: rooms[index].emplace<Room2>(); break;
        case 3: rooms[index].emplace<Room3>(); break;
        case 4: rooms[index].emplace<Room4>(); break;
    }

    float roomOffset = SCALE*2*5;
    glm::vec3 offset = parentRoomPosition;
    switch(index)
    {
        case 1: offset += glm::vec3(roomOffset, 0.0f, 0.0f); break;
        case 2: offset += glm::vec3(-roomOffset, 0.0f, 0.0f); break;
        case 3: offset += glm::vec3(0.0f, 0.0f, roomOffset); break;
        case 4: offset += glm::vec3(0.0f, 0.0f, -roomOffset); break;
    }

    float rotation = 90;
    number = dist(rng);
    switch(number)
    {
        case 1: rotation *= 0; break; 
        case 2: rotation *= 1; break; 
        case 3: rotation *= 2; break; 
        case 4: rotation *= 3; break;    
    }

    std::visit([&](auto& room) {
        room.initialize(offset, rotation);
    }, rooms[index]);
}

int main(void)
{
    //random number initialzie
    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(1, 4);

	// Initialise GLFW
	if (!glfwInit())
	{
		std::cerr << "Failed to initialize GLFW." << std::endl;
		return -1;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE); // For MacOS
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	// Open a window and create its OpenGL context
	window = glfwCreateWindow(windowWidth, windowHeight, "Lab 3", NULL, NULL);
	if (window == NULL)
	{
		std::cerr << "Failed to open a GLFW window." << std::endl;
		glfwTerminate();
		return -1;
	}
	glfwMakeContextCurrent(window);

	// Ensure we can capture the escape key being pressed below
	glfwSetInputMode(window, GLFW_STICKY_KEYS, GL_TRUE);
	glfwSetKeyCallback(window, key_callback);

	glfwSetCursorPosCallback(window, cursor_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

	// Load OpenGL functions, gladLoadGL returns the loaded version, 0 on error.
	int version = gladLoadGL(glfwGetProcAddress);
	if (version == 0)
	{
		std::cerr << "Failed to initialize OpenGL context." << std::endl;
		return -1;
	}

	// Prepare shadow map size for shadow mapping. Usually this is the size of the window itself, but on some platforms like Mac this can be 2x the size of the window. Use glfwGetFramebufferSize to get the shadow map size properly. 
    glfwGetFramebufferSize(window, &SHADOW_WIDTH, &SHADOW_HEIGHT);
    //NOTE: AI suggestion - Keep the actual shadow texture dimensions for saveDepthTexture().
    shadowMapWidth = SHADOW_WIDTH;
    shadowMapHeight = SHADOW_HEIGHT;
    //initializeShadowMap();

    //NOTE: AI suggestion - Load the separate depth-only shader for pass 1.
    depthProgramID = LoadShadersFromFile("../big_assignment/depth.vert", "../big_assignment/depth.frag");
    if (depthProgramID == 0) {
        std::cerr << "Failed to load depth-only shaders." << std::endl;
        glfwTerminate();
        return -1;
    }

    if (depthProgramID == 0) {
    std::cerr << "Depth shader failed!" << std::endl;
    }
    else {
        std::cout << "Depth shader loaded successfully!" << std::endl;
    }

    depthMvpMatrixID = glGetUniformLocation(depthProgramID, "MVP");
    initializeShadowMap();

	// Background
	glClearColor(0.2f, 0.2f, 0.25f, 0.0f);

	glEnable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);

	// Camera setup
    glm::mat4 viewMatrix, projectionMatrix;
	projectionMatrix = glm::perspective(glm::radians(FoV), (float)windowWidth / windowHeight, zNear, zFar);

    //light view setup
    lightViewMatrix = glm::lookAt(
        lightPosition,
        glm::vec3(278.0f, 0.0f, 278.0f), // Target on the floor
        lightUp
    );
    // Projection matrix for the light
    //NOTE: AI suggestion - Match the light projection to the shadow-map aspect ratio.
    lightProjectionMatrix = glm::perspective(
        glm::radians(depthFoV),
        (float)SHADOW_WIDTH / (float)SHADOW_HEIGHT,
        depthNear,
        depthFar
    );

    lightSpaceMatrix = lightProjectionMatrix*lightViewMatrix;

    glEnable(GL_DEPTH_TEST);

//AI-----------------------------------------------------------------
    glm::vec3 initialDirection = glm::normalize(lookat - eye_center);
    cameraYaw = glm::degrees(std::atan2(initialDirection.z, initialDirection.x));
    cameraPitch = glm::degrees(std::asin(initialDirection.y));
    updateCameraFront();
//--------------------------------------------------------------------

    std::vector<std::variant<Room1, Room2, Room3, Room4>> rooms;

    float roomOffset = SCALE*2*5;

    RoomConfig Layout[] = {
            //row1
            {RoomType::Room2, glm::vec3(roomOffset*0, 0, roomOffset*0), 0},
            {RoomType::Room1, glm::vec3(roomOffset*1, 0, roomOffset*0), 0},
            {RoomType::Room3, glm::vec3(roomOffset*(-1), 0, roomOffset*0), 0},
            {RoomType::Room4, glm::vec3(roomOffset*0, 0, roomOffset*1), 0},
            {RoomType::Room2, glm::vec3(roomOffset*0, 0, roomOffset*(-1)), 90}
    };

    //make space for module
        rooms.reserve(std::size(Layout));

        glm::vec3 position = glm::vec3(0);
        // Go through every entry in the layout
        for (const RoomConfig& config : Layout)
        {
            // Create the correct module type
            switch (config.type)
            {
                case RoomType::Room1:
                    rooms.emplace_back(Room1{});
                    break;

                case RoomType::Room2:
                    rooms.emplace_back(Room2{});
                    break;

                case RoomType::Room3:
                    rooms.emplace_back(Room3{});
                    break;

                case RoomType::Room4:
                    rooms.emplace_back(Room4{});
                    break;
            }

        // Initialise the module we just created
            std::visit([&](auto& module) {
                module.initialize(
                    position + config.offset,
                    config.rotation
                );
            }, rooms.back());
        }

    glm::vec3 parentRoomPosition(0.0f);

	do
	{
//AI----------------------------------------------------------------
		static float lastFrame = static_cast<float>(glfwGetTime());
        float currentFrame = static_cast<float>(glfwGetTime());
        float deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;
        processMovement(deltaTime);
        
        if(f3_view)
        {
            glm::vec3 cameraOffset = -cameraFront * f3_val + up * (0.25f * f3_val);
            viewMatrix = glm::lookAt(eye_center + cameraOffset, eye_center + cameraFront, up);
        }
        else
        {
            viewMatrix = glm::lookAt(eye_center, eye_center + cameraFront, up);
        }
//------------------------------------------------------------------
        //update light pos to look where user is looking
        lightPosition = eye_center;
        lightDirection = cameraFront;
        
        //must update where shadow looks so it can follow along aswell
        glm::vec3 shadowUp(0.0f, 1.0f, 0.0f);
        if (std::abs(glm::dot(lightDirection, shadowUp)) > 0.99f) {
            shadowUp = glm::vec3(0.0f, 0.0f, 1.0f);
        }

		glm::mat4 vp = projectionMatrix * viewMatrix;

        lightViewMatrix = glm::lookAt(
            lightPosition,
            lightPosition + lightDirection,
            shadowUp
        );
        lightSpaceMatrix = lightProjectionMatrix * lightViewMatrix;
    
        //Render shadow map
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
        glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
        glClear(GL_DEPTH_BUFFER_BIT);

        shadowPass = true;
        for (auto& roomVariant : rooms) {
            std::visit([&](auto& room) {
                room.render(lightSpaceMatrix, lightSpaceMatrix, glm::mat4(1.0f));
            }, roomVariant);
        }
        shadowPass = false;

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, windowWidth, windowHeight);

        //NOTE: AI suggestion - Clear the default framebuffer before drawing the camera view.
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);


        int change = checkPos(eye_center, parentRoomPosition);
        switch(change)
        {
            case 1: 
                std::swap(rooms[0],rooms[1]);
                std::swap(rooms[1],rooms[2]);
                parentRoomPosition = std::visit(
                    [](const auto& room) { return room.position; },
                    rooms[0]);

                replaceRoom(rooms, 1, parentRoomPosition, rng, dist);
                replaceRoom(rooms, 3, parentRoomPosition, rng, dist);
                replaceRoom(rooms, 4, parentRoomPosition, rng, dist);
                break;
            case 2: 
                std::swap(rooms[0],rooms[2]);
                std::swap(rooms[2],rooms[1]);
                parentRoomPosition = std::visit(
                    [](const auto& room) { return room.position; },
                    rooms[0]);

                replaceRoom(rooms, 2, parentRoomPosition, rng, dist);
                replaceRoom(rooms, 3, parentRoomPosition, rng, dist);
                replaceRoom(rooms, 4, parentRoomPosition, rng, dist);
                break;
            case 3: 
                std::swap(rooms[0],rooms[3]);
                std::swap(rooms[3],rooms[4]);
                parentRoomPosition = std::visit(
                    [](const auto& room) { return room.position; },
                    rooms[0]);
                
                replaceRoom(rooms, 2, parentRoomPosition, rng, dist);
                replaceRoom(rooms, 1, parentRoomPosition, rng, dist);
                replaceRoom(rooms, 3, parentRoomPosition, rng, dist);
                break;
            case 4: 
                std::swap(rooms[0],rooms[4]);
                std::swap(rooms[4],rooms[3]);
                parentRoomPosition = std::visit(
                    [](const auto& room) { return room.position; },
                    rooms[0]);
                
                replaceRoom(rooms, 2, parentRoomPosition, rng, dist);
                replaceRoom(rooms, 4, parentRoomPosition, rng, dist);
                replaceRoom(rooms, 1, parentRoomPosition, rng, dist);
                break;
        }

        std::visit([&](const auto& room) {
            parentRoomPosition = room.position;
        }, rooms[0]);
        

        for (auto& module : rooms)
        {
            std::visit([&](auto& currentRoom) {
                currentRoom.render(vp, lightSpaceMatrix, glm::mat4(1.0f));
            }, module);
        }

        

		// Swap buffers
		glfwSwapBuffers(window);
		glfwPollEvents();

	} // Check if the ESC key was pressed or the window was closed
	while (!glfwWindowShouldClose(window));

	// Clean up
	//wall.cleanup();
    for (auto& module : rooms)
        {
            std::visit([](auto& currentRoom) {
                currentRoom.cleanup();
            }, module);
        }

    glDeleteProgram(boxProgramID);
    glDeleteTextures(1, &wallTextureID);
    glDeleteTextures(1, &floorTextureID);

    
    //cleanup shadow map
    glDeleteFramebuffers(1, &shadowFBO);
    glDeleteTextures(1, &shadowDepthTexture);
    //NOTE: AI suggestion - Release the separately loaded depth shader program.
    glDeleteProgram(depthProgramID);

	// Close OpenGL window and terminate GLFW
	glfwTerminate();

	return 0;
}

static void key_callback(GLFWwindow *window, int key, int scancode, int action, int mode)
{

	if (key == GLFW_KEY_UP && (action == GLFW_REPEAT || action == GLFW_PRESS))
	{
		eye_center.y += 20.0f;
	}

	if (key == GLFW_KEY_DOWN && (action == GLFW_REPEAT || action == GLFW_PRESS))
	{
		eye_center.y -= 20.0f;
	}

	if (key == GLFW_KEY_LEFT && (action == GLFW_REPEAT || action == GLFW_PRESS))
	{
		eye_center.x -= 20.0f;
	}

	if (key == GLFW_KEY_RIGHT && (action == GLFW_REPEAT || action == GLFW_PRESS))
	{
		eye_center.x += 20.0f;
	}
	    
	if (key == GLFW_KEY_SPACE && (action == GLFW_REPEAT || action == GLFW_PRESS)) 
    {
        if(f3_view){
            f3_view = false;
        }
        else{
            f3_view = true;
        }
    }

	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
		glfwSetWindowShouldClose(window, GL_TRUE);
}

//AI-------------------------------------
static void cursor_callback(GLFWwindow* window, double xpos, double ypos)
{
    if (firstMouse) {
        lastMouseX = xpos;
        lastMouseY = ypos;
        firstMouse = false;
        return;
    }

    float xoffset = static_cast<float>(xpos - lastMouseX);
    float yoffset = static_cast<float>(lastMouseY - ypos);
    lastMouseX = xpos;
    lastMouseY = ypos;

    const float sensitivity = 0.1f;
    cameraYaw += xoffset * sensitivity;
    cameraPitch = glm::clamp(cameraPitch + yoffset * sensitivity, -89.0f, 89.0f);
    updateCameraFront();
}
//---------------------------------------------------------------------

//static void cursor_callback(GLFWwindow *window, double xpos, double ypos) {
//	if (xpos < 0 || xpos >= windowWidth || ypos < 0 || ypos > windowHeight) 
//		return;

	// Normalize to [0, 1] 
//	float x = xpos / windowWidth;
//	float y = ypos / windowHeight;

	// To [-1, 1] and flip y up 
//	x = x * 2.0f - 1.0f;
//	y = 1.0f - y * 2.0f;

//    const float scale = 250.0f;
//    lookat = glm::vec3(278.0f - x * scale,
  //                     278.0f + y * scale,
    //                   280.0f);

	//const float scale = 250.0f;
	//lightPosition.x = 278 - x * scale;
	//lightPosition.y = y * scale + 278;
    //lightPosition.z = 275;

	//std::cout << lightPosition.x << " " << lightPosition.y << " " << lightPosition.z << std::endl;
//}
