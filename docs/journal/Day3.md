# Day 3
  
## Starting Point
  
Day 2 ended with the renderer accepting two-dimensional pixel coordinates rather than requiring geometry to 
be expressed directly in OpenGL's normalized coordinate system.  
  
The rendering pipeline was:  
```
   pixel-space geometry
       ↓
   VBO
       ↓ 
   VAO
       ↓
   vertex shader
       ↓
   orthographic projection
       ↓
   OpenGL clip space
       ↓
   rasterization
       ↓
   fragment shader
       ↓
   framebuffer
```  
  
The next goal was to move away from demonstration geometry and begin drawing primitives useful to a GUI 
renderer.  
  
---
  
## Phase 3 Step 2 - Draw One Rectangle
  
### Goal
  
Draw a rectangle using the existing 2D pixel-coordinate rendering pipeline.  
  
OpenGL does not provide a rectangle primitive. The rectangle must instead be represented using triangles.  
  
A rectangle has four corners:  
```
    A:(400,200) -------- B:(880,200)
         |                    |
         |                    |
         |                    |
         |                    |
    D:(400,520) -------- C:(880,520)
```  
  
The rectangle used for testing therefore has:  
> x         = 400  
> y         = 200  
> width     = 480  
> height    = 320  
  
--- 
  
## Triangulating the Rectangle
  
OpenGL already knows how to rasterize triangles.  
  
The rectangle can therefore be decomposed into the triangles sharing a diagonal.  
  
One possible decomposition is:  
  
```
    A ---------------- B
    |               /  |
    |            /     |
    |         /        |
    |      /           |
    |   /              |
    D ---------------- C
```  
  
Using:  
> Triangle 1:   A-D-B  
> Triangle 2:   B-D-C  
  
The vertex data becomes:  

```c
static const float vertices[] = {
    /* Triangle 1 - ADB */
    400.0f, 200.0f,     // A: top-left  
    400.0f, 520.0f,     // D: bottom-left
    880.0f, 200.0f,     // B: top-right

    /* Triangle 2 - BDC */
    880.0f, 200.0f,     // B: top-right
    400.0f, 520.0f,     // D: bottom-left
    880.0f, 520.0f      // C: bottom-right
};
```  
  
No changes were required to the vertex attribute description.  
  
Each vertex still contains:  
>x,y  
  
and therefore remains:  
  
```c
glVertexAttribPointer(
        0,
        2,
        GL_FLOAT,
        GL_FALSE,
        2 * sizeof(float),
        (void *)0
);
```  
  
The VBO upload also remains unchanged because:  
  
```c
sizeof(vertices)
```  
  
automatically reflects the larger vertex array.  
  
---
  
## Drawing Six Vertices
  
The triangle implementation used:  
  
```c
glDrawArrays(GL_TRIANGLES, 0, 3);
```  
  
The rectangle contains two triangles and therefore six vertices:  
  
```c
glDrawArrays(GL_TRIANGLES, 0, 6);
```  
  
With `GL_TRIANGLES`, OpenGL interprets each independent group of three vertices as one triangle:  
  
>vertices 0, 1, 2 -> Triangle 1  
>vertices 3, 4, 5 -> Triangle 2  
  
The rasterized result is one solid rectangle.  
  
---
  
## Experiment - Changing the Diagonal
  
After successfully drawing the rectangle, the vertex ordering was changed to triangulate the rectangle using 
the opposite diagonal.  
  
Instead of  
  
```
    A ---------------- B
    |               /  |
    |            /     |
    |         /        |
    |      /           |
    |   /              |
    D ---------------- C
```    
the rectangle was decomposed as:  
```
    A ---------------- B
    |  \               |
    |     \            |
    |        \         |
    |           \      |
    |              \   |
    D ---------------- C
```  
  
Using:  
>Triangle 1: B-C-A  
>Triangle 2: D-C-A  
  
For example:  
  
```c
static const float vertices[] = {
    /* Triangle 1 - BCA */
    880.0f, 200.0f,     // B: top-right
    880.0f, 520.0f,     // C: bottom-right
    400.0f, 200.0f,     // A: top-left

    /* Triangle 2 - DCA */
    200.0f, 520.0f,     // D: bottom-left
    880.0f, 520.0f,     // C: bottom-right
    400.0f, 200.0f,     // A: top-left
};
```  
  
The resulting rendered rectangle was identical.  
  
This demonstrated that the rectangle is not itself an OpenGL primitive.  
  
The renderer understands:  
  
> Triangle  
> +  
> Triangle  
  
The application understands:  
  
> Rectangle  
  
Either diagonal can be used as long as the resulting triangles collectively cover the rectangular region 
without gaps.  
  
---
  
## Vertex Duplication
  
Using `glDrawArrays()` requires the shared vertices to appear more than once.  
  
For four unique rectangle corners:  
> A  
> B  
> C  
> D  
  
six vertex entries are currently supplied:  
  
> A D B  
> B D C  
  
or:  
  
> B C A  
> D C A  
  
Two vertices are therefore duplicated.  
  
This is acceptable for the current implementation because the goal is to understand and validate rectangle 
rendering without introducing another OpenGL mechanism.  
  
Indexed rendering could eliminate this duplication later, but it is not currently necessary.  
  
---
  
## Vertex Winding
  
The rectangle experiment also exposed another property of triangle geometry: vertices are ordered.  
  
A triangle is not merely the unordered set:  
  
> { A, B, C }  
  
It is submitted as an ordered sequence:  
  
> A -> B -> C  
  
Depending on the coordinate system, this produces clockwise or counterclockwise winding.  
  
OpenGL can use winding to determine the front and back faces of geometry when back-face culling is enabled.  
  
Back-face culling is not currently required for this 2D GUI renderer, but vertex ordering is nevertheless a 
property of the geometry rather than an arbitrary list of points.  
  
---
  
## Lessons Learned
  
### Rectangles Are an Application-Level Abstraction
  
OpenGL does not need to understand the concept of a rectangle.  
  
The renderer can translate:  
  
```
    rectangle
        ↓
    four corners
        ↓
    two triangles
        ↓
    OpenGL
```  
This is an important step toward Clay integration.  
  
Eventually Clay will provide a rectangle render command containing information such as:  
  
> position  
> dimensions  
> color  
  
The renderer will be responsible for converting that description into geometry OpenGL can draw.  
  
### Triangles Are the Fundamental Geometry
  
Changing the diagonal used to split the rectangle did not change the visible result.  
  
The important requirement is that the triangles collectively cover the desired region.  
  
### Existing Renderer Infrastructure was Reusable
  
Drawing a rectangle did not require a new shader, VAO, VBO type, projection system, or coordinate system.  
  
The existing pipeline built during Phases 1 through 3 Step 1 was already capable of drawing the new 
geometry.  
  
Only two fundamental things changed:  
> triangle vertex data  -> rectangle vertex data  
> draw 3 vertices       -> draw 6 vertices  
  
This is evidence that the existing rendering pipeline is beginning to provide useful abstraction rather than 
being specific to the original triangle demonstration.  
  
---
  
## End of Day 3
  
Phase 3 Step 2 is complete.  
  
The renderer can now draw a rectangle specified in pixel coordinates by decomposing it into two OpenGL 
triangles.  
  
The conceptual pipeline is now:  
  
```
    rectangle description
        ↓
    rectangle corners
        ↓
    two triangles
        ↓
    VBO / VAO
        ↓
    orthographic projection
        ↓
    OpenGL rasterization
        ↓
    rectangle on screen
```  
  
Next:  
  
## Phase 3 Step 3 - Draw Many Rectangles
  
The next step will move from hard-coded rectangle toward rendering multiple rectangles.  
  
This will likely introduce:  
  
> multiple rectangle geometry  
> per-vertex color  
> expanded vertex attributes  
> dynamic or batched vertex data  
  
This begins the transition from demonstrating individual OpenGL primitives to building the infrastructure 
needed to consume Clay rectangle render commands.  

