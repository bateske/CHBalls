# Golf course art direction

Every hole receives an explicit place in its course’s 18-hole pacing sheet.
The compiler records the resolved recipe alongside each baked hole. Individual
overrides refine composition; this is assisted procedural art, not a claim
that 450 maps were independently hand-drawn. All 450 were visually reviewed.

The v0.5 detail pass reshapes bough lighting and branches in the same 16×32
sprites, with two variants per course. The 128×16 panoramas reserve rows
0–5 for clouds/sun and 6–15 for land/landmarks, allowing independent scrolling
without larger SD records or art caches. Miniature architecture, cliff faces,
cloud shading and flowers use clustered pixels and restrained dither seams.
The runtime adds canopy sway, masked water wavelets and a bold vertical
swing meter. Course palettes, hole geometry and the 18-hole recipes are unchanged.

| Course | Art direction | Foliage | Horizon |
|---|---|---|---|
| pine valley | Pine cathedral | pine | ridge |
| cypress point | Cypress at sunset | cypress | ocean |
| st andrews old | Golden links | gorse | town |
| royal county down | Mourne mist | gorse | mountain |
| shinnecock hills | Copper fescue | scrub | dunes |
| national golf links | Windmill gold | oak | windmill |
| royal melbourne west | Silver gum | gum | heath |
| augusta national | Azalea garden | azalea | garden |
| oakmont | Emerald avenues | oak | town |
| sand hills | Prairie amber | scrub | dunes |
| muirfield | Rose dusk links | gorse | coast |
| royal dornoch | Highland heather | heather | mountain |
| merion east | Orchard light | oak | village |
| royal portrush | Atlantic jade | gorse | cliffs |
| pebble beach | Pacific afternoon | cypress | cliffs |
| fishers island | Island blue | cedar | islands |
| chicago golf club | Prairie estate | oak | estate |
| turnberry ailsa | Lighthouse coast | gorse | lighthouse |
| tara iti | Turquoise dunes | scrub | lagoon |
| pinehurst no2 | Longleaf copper | longleaf | pines |
| los angeles north | California gold | sycamore | city |
| sunningdale old | Purple heath | heather | forest |
| friars head | Seaside pines | pine | headland |
| kingston heath | Ochre heathland | gum | heath |
| north berwick west | Bass Rock light | gorse | rock |

Recipes and silhouettes: `tools/course_direction.py`. Landscape editing:
`tools/course_landscape.py`. Source conversion: `tools/real_courses.py`.
Change the recipe or its per-hole override, rebuild the course data and pack,
then inspect both tee and whole-hole views using `tools/review_landscapes.py`.

31 individually specified composition overrides supplement the 25 pacing sheets.
