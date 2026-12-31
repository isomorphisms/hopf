# Light on the Hopf link

## Purpose and types

Rotate two linked rings and see where the upright ring pierces the other
ring's soap film. Shading is a pure function of two interpolated inputs
(view-space normal and position), a straight RGBA colour, and a material
chosen once per draw. The camera looks toward negative z.

- Solid lighting maps a unit normal and a colour to a colour. The highlight
  moves across the tube as the user rotates it.
- Film lighting maps a unit normal, a position and a tint to a colour. The
  interference bands suggest changing thickness. They are illustrative,
  not a simulation of fluid flow.
- The combined operation maps two triples, one quadruple and one scalar to
  a quadruple. Material 0 selects the solid, 1 the film, 2 the unchanged tint.

The normal must be nonzero on the whole interpolated triangle. Opposite
film normals must give the same result. An alpha of zero must remain zero.
A flat colour needs no normalization. The renderer supplies the view
transform, depth test and straight-alpha blending. This backend accepts
fragment exports only. Input, triangulation and vertex work stay outside
the fragment function.

## Idriç attempt

Source `Hopf.idric` uses the Shader.Source checked tuple interface. Its
compatibility scalar is Double. The target is explicitly F32 with highp GLSL
ES 3.00 arithmetic. The compiler's lexer recognizes × but requires ASCII
subtraction at this revision.

The build pins isomorphisms/Idric at
`2734ac5a86610eddfab73b1644d72b4ac85a65ee` and
fuego-ironworks/idris-shader-backend at
`1bc5159d79101b522d8fcc5cb883bfeb837cec6f`. The shader job stages this file
in the backend's src directory after bootstrapping Idriç, installing its
compiler API and building backend.ipkg.

```
build/exec/idris2-glsles --cg glsles --directive float-width=f32 --directive float-precision=highp --directive dump-ir=../build/shaders/hopf.ir --source-dir src --output-dir ../build/shaders src/Hopf.idric -o hopf
```

## Result and evidence

The job must emit hopf.frag, hopf.ir and hopf.source-interface and validate
the fragment with glslangValidator. A shader build alone cannot establish
selection, drawing, Android installation or C67 hardware behaviour.
There is no fallback shader in this build.

## Language work exposed

The backend's interface parser only accepts fragment exports. A next step
would let a checked vertex export write clip position and two interpolated
triples. Link this fragment to the generated vertex stage and check that
a quarter turn moves the highlight and keeps the puncture in the disk.
A mismatched varying width should fail before linking.
