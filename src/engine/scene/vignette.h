#pragma once

// The vignette of the game (game.bb:659-668), made once, with the engine's scene commands. M3 step 3.5 moved it here
// from the debug scene of step 3.3.
//
//   VignetteTexture = LoadTexture("GFX\fog.jpg", 1)
//   Vignette = CreateSprite(Camera)
//   ScaleSprite(Vignette, Max(GraphicWidth / 1240.0, 1.0), Max(GraphicHeight / 960.0 * 0.8, 0.8))
//   EntityTexture(Vignette, VignetteTexture) : EntityBlend(Vignette, 2) : EntityOrder Vignette, -1000
//   MoveEntity(Vignette, 0, 0, 1.0)
//
// DEVIATION(D-184, OB-003): GraphicWidth and GraphicHeight are undeclared in the original (0), so its scale ignores the
// resolution; ours is the same formula on GraphicsWidth() / GraphicsHeight() (draw2d::VignetteBaseX / Y), which is
// still 1.0 x 0.8 at 960 x 544.
// ORIGINAL-BUG(OB-043), fixed: FitVignette below (DEVIATION D-177).
// DEVIATION(D-137): the x scale is widened by (960 / 544) / (800 / 600), the 16:9 screen over the 4:3 of the original's
// options.ini, so that the vignette still reaches the sides (plan 7.5). The sprite is drawn by the scene renderer in
// the world pass (a camera child, order -1000), before the blur.

#include "engine/draw2d/layout.h"
#include "engine/scene/scene.h"

namespace scene {

inline EntityId CreateVignette(Scene &scene, EntityId camera, TextureId fogTexture) {
    const EntityId vignette = scene.CreateSprite(camera);
    scene.ScaleSprite(vignette, draw2d::kVignetteScaleX, draw2d::kVignetteScaleY); // game.bb:664
    scene.EntityTexture(vignette, fogTexture);                                     // game.bb:665
    scene.EntityBlend(vignette, 2);                                                // game.bb:666 (multiply)
    scene.EntityOrder(vignette, -1000);                                            // game.bb:667
    scene.MoveEntity(vignette, 0.0f, 0.0f, 1.0f);                                  // game.bb:668
    return vignette;
}

// ORIGINAL-BUG(OB-043) / DEVIATION(D-177): the vignette's size for the camera's zoom (draw2d::VignetteZoomScale).
// Call before the frame is published; it changes nothing at zoom 1 and above. Presentation only.
inline void FitVignette(Scene &scene, EntityId vignette, float zoom) {
    const float s = draw2d::VignetteZoomScale(zoom);
    scene.ScaleSprite(vignette, draw2d::kVignetteScaleX * s, draw2d::kVignetteScaleY * s);
}

} // namespace scene
