# Raytracer

A C++ raytracer that loads scene description files and generates rendered images with recursive ray tracing. Example inputs include spheres, lights, and materials defined in `.scene` files.

## Build

From the `src` directory:

```
make
```

This will compile and produce an executable named `raytracer`.

## Usage

Run the program with a scene file:

```
./raytracer snow.scene
./raytracer toy.scene
```

## Project Structure

- `raytracer.cpp` — main program
- `*.scene` — example scene files (snow, toy, etc.)
- `src/`, `external/` — supporting code and libraries
