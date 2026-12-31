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

[The initial build](https://github.com/isomorphisms/hopf/actions/runs/52868828277)
compiled source with SHA-256
`9d5b1bf148845aaea6ba44b939d2e43d582b5429c40bbca6d62b4e097291f557`.
It produced the IR and interface, and glslangValidator accepted the emitted
fragment with SHA-256
`b7e65d46ce2ce4b5f295aa23f19a9c400ae7105709d1d5bf56f6ab2c54d8dcf8`.
The offscreen test loaded those bytes in Mesa llvmpipe. Removing the film
changed 53,739 pixels within the scene region. The front arc retained its
color while the rear arc changed. Reset reproduced every pixel. These are
host results. There is no fallback fragment in this build.

## Language work exposed

The backend's interface parser only accepts fragment exports. A next step
would let a checked vertex export write clip position and two interpolated
triples. Link this fragment to the generated vertex stage and check that
a quarter turn moves the highlight and keeps the puncture in the disk.
A mismatched varying width should fail before linking.

## Depth cue for the projected family

In a dense bundle the far arcs meet near arcs of similar colour. Pass the
existing camera-space position triple to the solid lighting function.
The new function takes two triples and a quadruple and returns a quadruple,
without effects. Positive camera z is near. Scale diffuse light by a bounded
monotone factor in [0.68,1.0] over the visible depth range. Leave specular
highlights, the bead's alpha and the flat UI alone. Keep more of each film's
own tint so the two overlapping sheets remain distinguishable. The existing
Idriç export and GLSL ES interface suffice. Check with the same compiler
command, depth and reset tests above, then time completed draws on Mesa.
