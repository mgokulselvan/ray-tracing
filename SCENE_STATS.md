# Scene Visibility Stats (overall totals)

Measured with `./build/raytrace <scene> analyze [threshold]` (threshold 1.0
unless noted). Each analyze run writes only `visibility_summary.md` in the
current directory (per-object Markdown table + scene totals, overwritten
each run); this file is the consolidated record of the totals across scenes.
Note: the `lit_visible_area` values below for scenes 7 and 11 were measured
with the earlier standalone direct-light estimator; geometric columns
(total/visible/projected) are estimator-independent, and the current
integrated estimator (see `VISIBILITY_MATH_AND_ALGORITHM.md` §4) will give
different lit values for the same thresholds.

## Overall totals per scene

| scene | description | objects | total_area | visible_area | projected_area | lit_visible_area | hits |
|---:|---|---:|---:|---:|---:|---:|---:|
| 3 | earth (single sphere) | 1 | 50.265482 | 20.826961 | 9.861553 | 0 (no lights) | 3,653,850 |
| 5 | quads | 5 | 80.000000 | 79.998914 | 44.504601 | 0 (no lights) | 7,513,345 |
| 7 | Cornell box (`analyze 1.0`) | 18 | 1,989,375.000000 | 1,443,120.010147 | 556,198.387457 | 12,970.809749 | 64,087,530 |
| 11 | triangle test in Cornell box (`analyze 1.0`) | 12 | 1,770,217.719100 | 1,515,960.248220 | 602,572.648701 | 824,758.243842 | 2,942,772 |
| 12 | glTF testone (single triangle) | 1 | 0.500000 | 0.500005 | 0.495463 | 0 (no lights in model) | 337,725 |

## Notes

- Scene 7 at other thresholds (same scene): lit-visible total = **287,280**
  at threshold 0.5, **0** at threshold 5.0. Its light (emission 15 over a
  130×105 quad) gives direct illumination of roughly 0.5–0.7 at wall centers
  and ≈12731 on the tall box's top face, so a threshold of 1.0 lights only
  small patches — verified against an independent numerical integral
  (max E ≈ 2.07 under scene 11's larger light; scene 7's is weaker).
- Scene 11's pyramid base triangles (ids 6, 7) report visible = 0: they are
  coplanar with the floor quad, which was added first and wins closest-hit
  ties.
- Scene 11's ceiling reports lit = 0 at any threshold: direct light only —
  the ceiling is behind the light's emitting side and is lit in the render
  only by bounce light, which this analysis does not count.
- Scene 3's sphere: exact visible cap for R=2 at distance 12 is
  4π(1 − 2/12)·2 = 20.944; measured 20.827 (−0.6%, grazing-edge clamping).
