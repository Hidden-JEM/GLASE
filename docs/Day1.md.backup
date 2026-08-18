# Day 1 Summary - GLFW/OpenGL/Clay GUI Project

Today took the project from an empty C/CMake skeleton to a functioning OpenGL pipeline capable of drawing a triangle.

### Project baseline
The project began with:  
```
GUI/
├── include/
│   └── third_party/
│       └── clay/
│           └── v0.14/
│               ├── LICENSE.md
│               └── clay.h
└── src/
```  
Clay is included as a vendored dependency, but the intent is not to commit third-party source into the public repo long-term. Instead, dependencies will be recreated through documentation/install steps.  
  
The project uses:  
```
C
CMake
GLFW
OpenGL
GLAD
Clay
```  
with the goal of eventually producing a reusable C GUI renderer that can consume Clay render commands.  
  
---  
  
## Phase 1 - Window and OpenGL lifecycle
### Step 1 - GLFW window
Implemented:  
```
glfwInit()
glfwCreateWindow()
glfwPollEvents()
glfwWindowShouldClose()
glfwDestroyWindow()
glfwTerminate()
```  
The first visible milestone was a completely empty black GLFW window.  
  
This established the initial renderer abstraction:  
```
renderer_init(...)
renderer_should_close()
renderer_poll_events()
renderer_shutdown()
```  
A deliberate architectural choice was made to hide GLFW from `main.c`.  
  
`main.c` knows about:
```
#include <renderer.h>
```  
but not:  
```
#include <GLFW/glfw3.h>
```  
That keeps platform/windowing details inside the renderer implementation.  
  
---  
  
## Step 2 - OpenGL context
The GLFW window was upgraded into an OpenGL-capable window by requesting:  
```
glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
```  
and then:  
```
glfwMakeContextCurrent(window);
```  
The actual WSL2 graphics environment reported:  
```
OpenGL 4.1 Core Profile
Mesa
D3D12
Intel Iris Xe
```  
So the actual path is roughly:  
```
C application
    ↓
OpenGL
    ↓
Mesa
    ↓
D3D12
    ↓
Intel Iris Xe
```  
This was also where the distinction between compile-time declarations and link-time implementations became
concrete.  
  
`glGetString()` compiled but initially failed to link because OpenGL itself had not yet been linked through:  
```
find_package(OpenGL REQUIRED)

target_link_libraries(gui
    PRIVATE
        OpenGL::GL
)
```  
  
---  
  
## Logger tangent
While adding runtime OpenGL diagnostics, a proper logging system became useful.  
  
A logger was added with:  
```
INFO
WARNING
ERROR
CRITICAL
```  
and macros such as:  
```
LOG_INFO(...)
LOG_WARNING(...)
LOG_ERROR(...)
LOG_CRITICAL(...)
```  
These macros automatically inject:  
```
__FILE__
__LINE__
```  
into the log output.  
  
Example:  
```
[2026-08-16 18:59:26] [INFO]
[/home/seamus/myGit/GUI/src/renderer.c:148]
Shader program created successfully, ID=3
```  
### Logger lessons
This introduced C variadic functions:  
```
void logger_log(
    LogLevel level,
    const char *file,
    int line,
    const char *format,
    ...
);
```  
and:  
```
va_list
va_start
vfprintf
va_end
```  
There were several useful mistakes:  
```
LOG_INFO accidentally copy-pasted four times
one comma replaced by a semicolon
logger_log originally lacked ...
```  
The last one produced:  
```
va_start used in function with fixed arguments
```  
which turned into a useful lesson about variadic functions.  
  
Another lesson came from trying to log strings containing `%`.  
  
Because the logger ultimately uses `vfprintf()`, `%` is interpreted as a format specifier.  
  
A literal percentage sign must therefore be:  
```
%%
```   
This also demonstrated why a logger inherits all the sharp edges of `printf`.  
  
---  
  
## Step 3 - Clear framebuffer
The renderer gained a real beginning-of-frame operation:  
```
void renderer_begin_frame(void)
{
    glClearColor(
        0.40f,
        0.12f,
        0.66f,
        1.0f
    );

    glClear(GL_COLOR_BUFFER_BIT);
}
```  
The previously black window became purple.  
  
This introduced the idea of the framebuffer and the distinction between:  
```
configure clear color
        ↓
clear back buffer
        ↓
draw
        ↓
swap buffers
```  
The current main loop became:  
```
while (!renderer_should_close())
{
    renderer_poll_events();

    renderer_begin_frame();

    /* rendering */

    renderer_end_frame();
}
```  
and:  
```
renderer_end_frame()
```  
currently performs:  
```
glfwSwapBuffers(window);
```  
  
---  
  
## Step 4 - Event loop and resize handling
A framebuffer resize callback was introduced:  
```
static void framebuffer_size_callback(
    GLFWwindow *window_handle,
    int width,
    int height)
{
    (void)window_handle;

    glViewport(
        0,
        0,
        width,
        height
    );
}
```  
and registered with:  
```
glfwSetFramebufferSizeCallback(
    window,
    framebuffer_size_callback
);
```  
This introduced the callback pattern:  
```
GLFW event
    ↓
GLFW calls function pointer
    ↓
our callback executes
```  
The `(void)window_handle;` pattern was also introduced as a deliberate way to acknowledge an unused required
parameter under:  
```
-Wall
-Wextra
-Wpedantic
```  
An important practical discovery was that moving:  
```
renderer_poll_events();
```  
to the top of the frame loop fixed the disappearing-cursor behavior under WSL2.  
  
So the final event-loop order became:  
```
poll events
    ↓
begin frame
    ↓
draw
    ↓
swap buffers
```  
  
---  
  
# Phase 2 - Actual OpenGL rendering
## Step 1 - Shader program
Two minimal GLSL shaders were embedded as C strings.  
  
Vertex shader:  
```
#version 330 core

layout (location = 0) in vec3 position;

void main()
{
    gl_Position = vec4(position, 1.0);
}
```  
Fragment shader:  
```
#version 330 core

out vec4 fragment_color;

void main()
{
    fragment_color = vec4(0.20, 0.80, 0.30, 1.0);
}
```  
## Shader concepts learned
The vertex shader runs once per vertex.  
  
Its job here is simply:  
```
position in
    ↓
gl_Position out
```  
The fragment shader runs for generated fragments and determines their color.  
  
Its current job is simply:  
```
everything = green
```  
The two shader stages are compiled independently:  
```
glCreateShader()
glShaderSource()
glCompileShader()
glGetShaderiv()
glGetShaderInfoLog()
```  
and then linked into a program:  
```
glCreateProgram()
glAttachShader()
glLinkProgram()
glGetProgramiv()
glGetProgramInfoLog()
```  
That shader program is then activated with:  
```
glUseProgram(shader_program);
```  
  
---  
  
# GLAD
## Modern OpenGL function declarations were not available through GLFW alone.
  
This showed up as warnings such as:  
```
implicit declaration of function glCreateShader
implicit declaration of function glUseProgram
```  
A GLAD header was added.  
  
Because the selected GLAD header was a header-only implementation, one translation unit defines:  
```
#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
```  
and GLFW is prevented from including its own OpenGL headers with:  
```
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
```  
After the GLFW context is created and made current:  
```
int version = gladLoadGL(glfwGetProcAddress);
```  
loads the OpenGL entry points.  
  
This was another useful distinction:  
```
GLAD header
    ↓
compiler knows function declarations

GLAD implementation
    ↓
storage exists for function pointers

gladLoadGL()
    ↓
actual OpenGL functions are resolved
```  
  
---  
  
## Step 2 - VBO and VAO
Triangle geometry was defined as:  
```
static const float vertices[] = {
     0.0f,  0.5f, 0.0f,
    -0.5f, -0.5f, 0.0f,
     0.5f, -0.5f, 0.0f
};
```
The first new object was the VBO - Vertex Buffer Object.  
  
Conceptually:  
```
CPU C array
    ↓
glBufferData()
    ↓
OpenGL vertex buffer
```  
Created through:  
```
glGenBuffers(1, &vbo);
glBindBuffer(GL_ARRAY_BUFFER, vbo);

glBufferData(
    GL_ARRAY_BUFFER,
    sizeof(vertices),
    vertices,
    GL_STATIC_DRAW
);
```  
The VBO owns the vertex bytes.  
  
Then came the VAO - Vertex Array Object.  
  
The VAO describes how those bytes should be interpreted as shader inputs.  
  
The vertex shader says:  
```
layout (location = 0) in vec3 position;
```  
so OpenGL is configured with:  
```
glVertexAttribPointer(
    0,
    3,
    GL_FLOAT,
    GL_FALSE,
    3 * sizeof(float),
    (void *)0
);

glEnableVertexAttribArray(0);
```  
Meaning:  
```
attribute location 0
3 components
float
stride = 3 floats
offset = 0
```
  
---  
  
## Important VAO/VBO lesson
The first attempt produced no triangle.  
  
The problem was the setup order.  
  
Originally:  
```
bind VAO
    ↓
glVertexAttribPointer()
    ↓
create/bind VBO
```  
That was wrong.  
  
`glVertexAttribPointer()` records not only the layout, but also the currently bound `GL_ARRAY_BUFFER` as the 
source of that attribute.  
  
The correct sequence is:  
```
bind VAO
    ↓
bind VBO
    ↓
upload VBO data
    ↓
glVertexAttribPointer()
    ↓
enable attribute
```  
That was probably the most useful OpenGL-specific bug of the day.  
  
---  
  
## Step 3 - Draw triangle
With everything wired together, the actual draw call was tiny:  
```
glBindVertexArray(vao);

glDrawArrays(
    GL_TRIANGLES,
    0,
    3
);
```  
Meaning:  
```
interpret vertices as triangles
start at vertex 0
draw 3 vertices
```  
And finally:  
```
Purple framebuffer
        +
green fragment shader
        +
3 vertices
        =
GREEN TRIANGLE
```  
At the end of the day, the rendering pipeline now looks like:  
```
C vertex array
    ↓
VBO
    ↓
VAO
    ↓
vertex shader
    ↓
rasterization
    ↓
fragment shader
    ↓
framebuffer
    ↓
GLFW buffer swap
    ↓
window
```  
  
---  
  
## Architectural changes made today
The project evolved toward clearer subsystem boundaries.  
  
`main.c` currently knows about:  
```
renderer lifecycle
Clay
application loop
```  
but does not know directly about:  
```
GLFW
GLAD
OpenGL object IDs
shader compilation
framebuffer callbacks
```  
Those remain inside `renderer.c`.  
  
The renderer API now contains:  
```
renderer_init(...)
renderer_should_close()
renderer_poll_events()
renderer_begin_frame()
renderer_end_frame()
renderer_shutdown()
```  
The logger is a separate reusable subsystem:  
```
include/logger.h
src/logger.c
```  
and is independent of Clay/OpenGL/GLFW.  
  
That makes it potentially reusable in future C projects.  
  
---  
  
## Legal/project-organization decisions
The project was placed under the MIT License.  
  
Source files use a normal block comment:  
```
/*
 * Copyright (c) 2026
 * James E. Mick
 *
 * Licensed under the MIT License.
 * See LICENSE in the project root for license information.
 */
```  
rather than
```
/**
```  
so `/** ... */` remains available specifically for Doxygen-style API documentation.  
  
Third-party source retains its original licensing.  
  
Clay's own license is stored with the dependency rather than being replaced with the projects MIT header.  
  
The project also moved toward not committing third-party libraries directly. Instead, the intended eventual 
public repo will likely have dependency documentation/bootstrap logic that retrieves pinned upstream 
versions.  
  
Generated artifacts are excluded:  
```
/build/
compile_commands.json
*.log
third-party fetched dependencies
```  
The project roadmap remains committed because it describes where the project is going, while Git history 
records how it got there.  
  
---  
  
## Git history as development journal
The branch/commit structure now preserves the learning sequence:  
```
phase1-step1-glfw-window
phase1-step2-OpenGL-context
phase1-tangent-implement-logger
phase1-step3-clear-screen
phase1-step4-event-loop

phase2-step1-shader-program
phase2-step2-VAO_VBO
phase2-step3-draw-triangle
```  
That ended with:  
```
d396cda Draw a triangle!
a44b8d7 Add vertex array and buffer objects (VAO/VBO)
94d134f Add OpenGL shader program
...
c91c35b Establish initial CMake and Clay project skeleton
```  
Which is already turning Git into the detailed implementation log that the discarded `ROADMAP/` scratch-code 
directory was originally trying to become.  
  
# Day 1 result
At the start:  
```
empty C files
+ clay.h
+ CMake
```  
At the end:  
```
responsive GLFW window
+ OpenGL 4.1 Core context
+ GLAD loading
+ framebuffer management
+ event callbacks
+ logging subsystem
+ shader compilation/linking
+ VBO
+ VAO
+ actual GPU draw call
+ giant green triangle
```
