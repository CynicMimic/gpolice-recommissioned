#pragma once

// In a city frustum clip.w is -eye.z. Computing the two rows of P*MV
// independently at multi-million-unit world coordinates can lose the
// separation of a grille and its fan. Project the same W for both rows.
// Keep this identical in the world, shadow blockers and GL_EQUAL replay.
#define WOJ_CITY_CLIP_GLSL \
    "uniform int cityDepth;\n" \
    "vec4 sceneClip(){vec4 p=ftransform();" \
    "if(cityDepth!=0)p.z=gl_ProjectionMatrix[3].z-gl_ProjectionMatrix[2].z*p.w;" \
    "return p;}\n"
