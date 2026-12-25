This code was a rough rip from the source, not directly compiled together using git, because of this, some files may be missing, please notify IMMEDIATELY via creating an issue, some images may also be missing.

Compile using this command.
`g++ main.cpp -lsdl3 -lsdl3_image -lsdl3_ttf -O3 -march=native -fopenmp -g -Wno-stringop-overflow`
replace g++ with your C++ compiler, get these SDL libraries.... at least -O1 IS REQUIRED FOR USABLE SPEED, INCERASE IT FOR EVEN MORE and tbh its probably littered with warnings so good luck compiling it on a non g++, march and fopenmp are not required, so long as you don't need fast shaders. Now, here is the programming language summary. -g is simply a debug part and can be omitted, especially if your compiler doesn't support it.

Please install the glm mathmatics header, it is required.
<img width="1871" height="902" alt="image" src="https://github.com/user-attachments/assets/749227c3-d5d9-4ed6-a489-7d834e626fab" />

# Learning This Language

This guide is for programmers who already know how code works and want to pick up how this language does things, including its syntax, types, arrays, functions, and a few distinctive behaviors.

## Comments and Imports

Line comments start with `#` and run to the end of the line:

```
# This is a comment
int count = 1;
```

You can pull in code from another file with `import` followed by the file path up to the newline:

```
import std
import test.mod
```

## Variables and Basic Types

Core primitive types are `int`, `float`, `char`, and `void`. Statements are separated by semicolons (`;`), and variables can be declared with or without an initial value:

```
int n = 42;
float ratio = 0.75;
char letter = "x";

int later;
later = 10;
```

You can also convert values explicitly by placing a type in parentheses before an expression, such as `(int)ratio` or `(float)n`.

## Operators and Expressions

Standard arithmetic (`+`, `-`, `*`, `/`) and comparisons (`<`, `<=`, `>`, `>=`, `==`, `!=`, `===`, `!==`) work much like C-style languages, alongside `&` (and), `|` (or), and `!` (not).

Operators can be applied on arrays.


## Control Flow

Unlike most other programming languages, Semicolons are mandatory after `if`, `while` and `for` statements/loops.

### `if` and `else`

Conditions evaluate as integer truthiness, and branches take expressions or braced blocks:
```
if x > 0 {
    x = x - 1;
} else {
    x = 1;
};
```

### `while` and `for`

Use `while` to loop while a condition holds, and `for` for counter-style loops. Both support `break` and `continue`:

```
while n > 0 {
    n = n - 1;
    if n == 5 {
        continue;
    }
    if n == 2 {
        break;
    }
};

for (int i = 0; i < 4; i = i + 1;) {
    x = x + i;
};
```

## Arrays and `size`
Unfortunately, at this moment, array literals and string literals may not be empty. If you need an empty array, simply declare a sentinel array without defining it, zero initialization will make it empty.
Fixed-size arrays declare a count in brackets, while flexible/dynamic arrays omit the count (`[]`). Tuple-like parenthesized lists `( ... )` and string literals `"..."` construct arrays:

```
int[3] fixed_nums = (1, 2, 3);
int[] dyn_nums = (4, 5);
int first = fixed_nums[0];
```

You can concatenate two arrays with `&&` and query an array's element count using `size`:

```
int[] combined = fixed_nums && dyn_nums;
int total_items = size combined;
```

## Structs

Define a struct with `struct` and a name, followed by a block of fields. Access fields with `.`:

```
struct Point {
    int x;
    int y;
};

Point pt = (3, 7);
int px = pt.x;
```

## Functions and Overloading

Functions are written using function declarator syntax on a variable, with a `{ ... }` body and `return` to pass back a value:

```
int(int a, int b) add = {
    return a + b;
};

int result = add(2, 3);
```

Multiple functions can share the same name as long as their parameter lists differ, allowing type-based overloading at the call site.






# Standard Library Functions (`std`)

This reference lists the functions available in the `std` environment and how each one behaves.

## UI, Input, & Display

- **`print(char[] str)`**: Prints `str` to stdout.
- **`GenericButton(char[] name, int x, int y, int w, int h)`**: Checks if a matching button press was recorded, queues a button UI request using current style colors (`style_background`, `style_foreground`, `style_pressed`) and relative offsets, and returns `1` or `0`.
- **`GenericLabel(char[] name, int x, int y, int sz)`**: Queues a text label request using current style colors and relative offsets.
- **`PushPopup(int x, int y, int w, int h)`**: Queues a popup request using current style colors and relative offsets, and pushes `(x, y)` onto the relative offset stack.
- **`PopPopup()`**: Pops the most recent entry from the relative offset stack.
- **`GenericInputText(char[] *src, int x, int y, int w, int h)`**: Checks prior feedback, reads style colors (`style_background`, `style_foreground`, `style_selected`, `style_aceil`), and queues a text input request pointing to `src`.
- **`AddMeshButton(char[] category, char[] button, int handle)`**: Copies a matching soft-body mesh by handle and queues a mesh button request.
- **`AddSetting(char[] name, char[] default, char[] *src)`**: Queues a settings request with a setting name, default value, and pointer to a string buffer.
- **`IsKeyPressed(char[] name)`**: Checks the keyboard state by key name and returns `1` or `0`.
- **`LoadSurface(char[] s)`**: Loads an image file and returns its surface pointer as an integer pointer.
- **`SurfaceDimensions(int *surf)`**: Returns a 2-element integer array containing the width and height of a surface.

## Soft-Body Meshes, Vertices, Constraints, Ropes, & Contacts

- **`GetMeshArray()`**: Returns an array of all current soft-body mesh handles/IDs.
- **`ReadMeshFlag(int meshHandle)`** / **`WriteMeshFlag(int meshHandle, int ID)`**: Reads or sets a soft-body mesh's `FLAGS` integer.
- **`ReadMeshTime(int meshHandle)`** / **`WriteMeshTime(int meshHandle, float time)`**: Reads or sets a soft-body mesh's `time` value.
- **`ReadMeshPower(int meshHandle)`** / **`WriteMeshPower(int meshHandle, float power)`**: Reads or sets a soft-body mesh's `power` value.
- **`ReadMeshGravity(int meshHandle)`** / **`WriteMeshGravity(int meshHandle, float gravity)`**: Reads or sets a soft-body mesh's `gravityScale` value.
- **`AddMesh(Vertex[] V, DistanceConstraint[] C, int[3][] T)`**: Creates a soft-body mesh from vertices, distance constraints, and triangle index triples, adds it to the mesh list, and returns its new handle/ID.
- **`GetVertexCount(int meshHandle)`** / **`GetInitialVertexCount(int meshHandle)`**: Returns the vertex count or initial vertex count for a soft-body mesh.
- **`ReadVertex(int meshHandle, int c)`** / **`WriteVertex(int meshHandle, int c, Vertex vertex)`**: Reads or updates vertex `c` on a soft-body mesh.
- **`ReadInitialVertex(int meshHandle, int c)`** / **`WriteInitialVertex(int meshHandle, int c, Vertex vertex)`**: Reads or updates initial vertex `c` on a soft-body mesh.
- **`GetDistanceConstraintCount(int meshHandle)`**: Returns the number of distance constraints on a soft-body mesh.
- **`ReadDistanceConstraint(int meshHandle, int c)`** / **`WriteDistanceConstraint(int meshHandle, int c, DistanceConstraint vertex)`**: Reads or updates distance constraint `c` on a soft-body mesh.
- **`GetTriangleCount(int mesh)`**: Returns the triangle count for a soft-body mesh.
- **`ReadTriangle(int mesh, int idx)`** / **`WriteTriangle(int mesh, int idx, int[3] indices)`**: Reads or updates a triangle's three vertex indices on a soft-body mesh (and recalculates bounds on write).
- **`Reset(int Handle)`**: Resets a mesh or body matching `Handle`.
- **`Delete(int Handle)`**: Deletes a matching mesh or body by handle/ID, or erases a rope entry by index.
- **`RopeAdd(Rope a)`**: Appends a `Rope` connection to the rope list.
- **`GetRopeCount()`**: Returns the number of ropes.
- **`ReadRope(int i)`** / **`WriteRope(int i, Rope rope)`**: Reads or updates rope `i`.
- **`DeleteRope(int Rope)`**: Deletes rope at index `Rope`.
- **`GetContactAmount(int ID)`**: Returns the number of contact records collected for `ID` across soft-body meshes.
- **`readContact(int ID, int c)`**: Reads contact `c` for `ID` into a `Contact` struct.

## Bodies & Fires

- **`GetBodyArray()`**: Returns an array of all current body handles/IDs.
- **`NewBody()`**: Creates a new body, assigns an ID, and returns it.
- **`ReadPlayerBody(int bodyHandle)`** / **`WritePlayerBody(int bodyHandle, Body b)`**: Reads or updates a body's fields (including nested `suppliedInputs`) by handle.
- **`Kill(int bodyHandle)`**: Generates meshes from the body, adds them to the soft-body mesh list, removes the body, and returns the new mesh IDs.
- **`ExtractOwnedMeshes(int handle)`**: Moves meshes owned by a body into the main soft-body mesh list with new IDs and returns those IDs.
- **`ReturnOwnedMesh(int handle, int[] meshs)`**: Moves the specified soft-body meshes from the main list into the body's owned meshes.
- **`GetFireCount()`**: Returns the number of active fire entries.
- **`NewFire()`**: Adds a new fire entry.
- **`ReadFire(int idx)`** / **`WriteFire(int idx, Fire a)`**: Reads or updates fire entry `idx`.

## Selection & Cameras / Shaders

- **`GetSelectedMesh()`** / **`GetSelectedBody()`**: Returns the handle/ID of the currently selected mesh or body, or `-1` if none is selected.
- **`NewCamera(char[] name)`**: Creates a new camera in the camera array with a `960x640` surface, depth buffer, FOV `75`, and the given name.
- **`ReadCamera(char[] name)`** / **`WriteCamera(char[] name, Camera o)`**: Reads or updates a named camera's fields (and reallocates depth buffer if surface size changes).
- **`ClearShaders(char[] name)`**: Resets shader mode to `3` and clears sky and ground shaders on the named camera.
- **`NewShader(char[] name, int shaderType, float[] args)`**: Adds a shader with float arguments to the named camera's sky/ground shader lists based on shader mode, or updates shader mode when `shaderType` is `34` or `35`.

## File I/O

- **`Open(char[] path, char[] mode)`**: Opens a file and returns a handle (`-1` on failure).
- **`Read(int handle, int maxBytes)`**: Reads up to `maxBytes` from an open file handle and returns it as a `char[]`.
- **`Write(int handle, char[] data)`**: Writes `data` to an open file handle, flushes it, and returns bytes written (`-1` on failure).
- **`Close(int handle)`**: Closes an open file handle and returns `0` on success or `-1` on failure.

## Math, Conversions, & Script Helpers

- **`abs(int x)`**: Returns the absolute value of `x`.
- **`sqrt(float x)`**, **`sin(float x)`**, **`cos(float x)`**, **`tan(float x)`**, **`asin(float x)`**, **`acos(float x)`**, **`atan(float x)`**, **`atan2(float y, float x)`**, **`sinh(float x)`**, **`cosh(float x)`**, **`tanh(float x)`**, **`exp(float x)`**, **`ln(float x)`**, **`log10(float x)`**, **`log(float x, float base)`**, **`pow(float base, float exp)`**, **`ceil(float x)`**, **`floor(float x)`**, **`round(float x)`**: Standard math functions returning `float`.
- **`rand()`**, **`randInt(int min, int max)`**, **`seed(int val)`**: Generates a random `float` in `[0.0, 1.0)`, a random `int` in `[min, max]`, or seeds the random generator.
- **`clamp(float val, float min, float max)`**, **`min(float a, float b)`**, **`max(float a, float b)`**, **`lerp(float a, float b, float t)`**: Clamps `val` to `[min, max]`, returns the smaller or larger of `a` and `b`, or linearly interpolates between `a` and `b` by `t`.
- **`atoi(char[] str)`**, **`atof(char[] str)`**, **`itoa(int val)`**, **`ftoa(float val)`**: Converts between strings (`char[]`) and numbers.
- **`MeshExists(int meshHandle)`** / **`BodyExists(int meshHandle)`**: Script helper functions that search `GetMeshArray()` or `GetBodyArray()` and return `1` if found or `0` otherwise.
