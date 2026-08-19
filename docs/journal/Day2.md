# Day 2

## Starting Point

Day 1 ended with a working OpenGL rendering pipeline capable of drawing a triangle using normalized OpenGL coordinates.  
  
The rendering pipeline was:  
```
C vertex data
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
```  
The triangle vertices were expressed directly in OpenGL clip-space-like coordinates:  
>x: -1.0 to +1.0  
>y: -1.0 to +1.0

This is suitable for learning OpenGL, but inconvenient for GUI rendering.  
  
---
  
## Phase 3 Step 1 - Orthographic Coordinates
### Goal
Allow renderer geometry to be specified using pixel coordinates rather than OpenGL's normalized coordinate system.  
  
For GUI rendering, use a coordinate system with the origin in the top-left corner:  
```
(0,0) -------------------- (width,0)
  |
  |
  |
  |
(0,height) --------------- (width,height)
```  
X increases from left to right.  
  
Y increases from top to bottom.  
  
---
  
## Vertex Data
  
The vertex format was simplified from three-dimensional positions:  
>x,y,z

to two-dimensional positions:  
>x,y

The test triangle can therefore be described directly in pixel coordinates:  
```
      (640,100)
           ▲
          / \
         /   \
        /     \
       /       \
 (320,500)---(960,500)
 ```  
 For the initial 1280x720 framebuffer, this places the triangle near the center of the window.  
  
---
  
## Orthographic Projection
  
OpenGL still requires vertex positions to eventually be expressed in clip space.  
  
The renderer therefore translates pixel coordinates into OpenGL coordinates using an orthographic projection.  
  
For X:  
> x_clip = (2 * x_pixel / width) - 1

For Y:
> y_clip = 1 - (2 * y_pixel / height)

The negative Y scaling converts OpenGL's positive-Y-up coordinate system into the positive-Y-down convention commonly used by GUI systems.  
  
Examples for a 1280x720 framebuffer:  
```
Pixel		OpenGL
-----		------
(  0,   0)	(-1,+1)
(640, 360)	( 0, 0)
(1280,720)	(+1,-1)
```  
---  
  
## Projection Matrix
  
The coordinate conversion is represented using a 4x4 matrix:  
```
[	2/w	  0		0	-1	]
[	 0	-2/h		0	 1	]
[	 0	  0		0	 0	]
[	 0	  0		0	 1	]
```  
The matrix is constructed by the renderer based on the current framebuffer dimensions.  
  
---
  
## Shader Uniform
  
The vertex shader gained its first uniform:  
> uniform mat4 projection;

Unlike vertex attributes, which can contain different data for each vertex, the projection uniform remains constant while the vertices are drawn.  
  
The vertex shader now performs:  
  
> gl_Position = projection * vec4(position, 0.0, 1.0);

The renderer uploads the matrix using:  
> glUniformMatrix4fv()

This produces the new pipeline:  
```
pixel coordinate
    ↓
vec2 vertex position
    ↓
orthographic projection
    ↓
OpenGL clip coordinate
    ↓
rasterization
```  
---
## Resize Handling
The projection depends on framebuffer width and height.  
  
When GLFW reports a framebuffer resize, the renderer:  
1. updates the OpenGL viewport;
2. rebuilds the orthographic projection using the new dimensions;
3. uploads the updated projection to the shader.

Geometry therefore remains positioned using pixel coordinates relative to the top-left corner of the framebuffer.  
  
A vertex at:
>(640,100)

remains:
>640 pixels from the left edge
>100 pixels from the top edge

regardless of framebuffer size.  
  
This also means the geometry is not automatically centered when the window changes size. Responsive positioning will eventually be the responsibility of the GUI layout system rather than the OpenGL renderer.  
  
---
  
## Lessons Learned
### OpenGL Coordinates Do Not Need to Leak Into the Renderer API
  
OpenGL ultimately wants normalized clip coordinates, but application geometry does not need to be expressed that way.  
  
The vertex shader provides a useful boundary:  
```
application-friendly representation
              ↓
         transformation
              ↓
    GPU-friendly representation
```  
  
For this renderer, pixel coordinates are substantially more useful than normalized coordinates.  
  
### Coordinate-System Conventions Are a Design Decision
  
The renderer deliberately uses:  
```
origin = top-left
+X = right
+Y = down
```
rather than exposing OpenGL's conventional coordinate orientation.
  
This matches the coordinate system expected by typical 2D GUI layout code and should make later Clay integration considerably simpler.  
  
### Uniforms and Vertex Attributes Serve Different Purposes
  
Vertex attributes describe data that varies between vertices.  
```
position
color
texture coordinate
etc.
```  
  
Uniforms describe values shared by the shader invocations for a draw.  
```
projection matrix
transformation data
etc.
```  
  
The orthographic projection was the project's first use of a shader uniform.  
  
---
  
## End of Day 2
Phase 3 Step 1 is complete.  
  
The renderer can now draw geometry specified in two-dimensional pixel coordinates using a top-left origin.  
  
The rendering pipeline is now:  
```
pixel-space geometry
    ↓
VBO
    ↓
VAO
    ↓
vertex shader
    +
orthographic projection uniform
    ↓
OpenGL clip space
    ↓
rasterization
    ↓
fragment shader
    ↓
framebuffer
```
  
Next:  
  
## Phase 3 Step 2 - Draw One Rectangle
  
Replace the test triangle with rectangle geometry and begin moving from OpenGL demonstration geometry toward primitives useful to a GUI renderer.