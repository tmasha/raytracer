# Scene format

A scene is a JSON object (`//` and `/* */` comments are allowed) with these sections:

```jsonc
{
  "render":    { ... },   // optional: image size, samples, ...
  "camera":    { ... },   // optional
  "sky":       ...,       // optional: light from the background (default black)
  "materials": { "name": { ... }, ... },
  "objects":   [ { ... }, ... ]
}
```

Vectors are `[x, y, z]`. Colours are `[r, g, b]` in linear RGB, or a single number for grey.
Unknown properties are errors, so a typo is reported with its location instead of being ignored.

## render

| Property | Default | Meaning |
|---|---|---|
| `width`, `height` | 960, 540 | image size in pixels |
| `samples` | 64 | paths per pixel |
| `max_bounces` | 12 | longest path |
| `exposure` | 1 | brightness multiplier before tone mapping |
| `clamp` | 10 | maximum brightness of a single path, which removes rare bright "firefly" pixels. 0 turns it off; the clamp darkens tiny bright caustics slightly. |
| `seed` | 1 | random seed |

Every one of these can be overridden on the command line.

## camera

| Property | Default | Meaning |
|---|---|---|
| `position` | `[0, 1, 4]` | eye position |
| `target` | `[0, 0.5, 0]` | point looked at |
| `up` | `[0, 1, 0]` | which way is up |
| `fov` | 40 | vertical field of view in degrees |
| `aperture` | 0 | lens diameter; larger values give a shallower depth of field |
| `focus_distance` | distance to `target` | distance that is in sharp focus |

## sky

Either a single colour, or a gradient `{ "zenith": c, "horizon": c, "ground": c }`. Rays that hit
nothing take their light from the sky, so it lights the scene like an overcast sky would.

## materials

| `type` | Properties |
|---|---|
| `diffuse` | `color` (default 0.8): matte surface |
| `metal` | `color` (reflectance), `roughness` 0 (mirror) to 1 (very blurry) |
| `glass` | `ior` (index of refraction, default 1.5), `color` (tint, default white) |
| `light` | `color` (default white), `intensity` (default 1): emits light from its front side |

## objects

Every object has a `type` and a `material` name.

| `type` | Properties |
|---|---|
| `sphere` | `center`, `radius` |
| `quad` | `corner`, `u`, `v`: the parallelogram `corner + s·u + t·v` for s, t in [0, 1]. It faces along `cross(u, v)`, which matters for lights. |
| `box` | `min`, `max`, optional `rotate` (degrees about x, y, z, around the box centre) |
| `mesh` | `file` (OBJ, relative to the scene file), optional `size` (fit the largest dimension to this, centred on the origin and resting on y = 0), `scale`, `rotate`, `position`, `smooth` (default true) |

Lights can be spheres or quads (including boxes).

## Bundled scenes

- `cornell.json`: Cornell box with a glass ball and a brushed-metal ball.
- `spot.json`: Spot the cow under an evening sky, with depth of field.
- `materials.json`: every material type in a row.
