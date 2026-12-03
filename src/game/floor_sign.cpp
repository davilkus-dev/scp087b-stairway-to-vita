#include "game/floor_sign.h"

#include "game/floor_placement.h"

#include <cstring>

namespace game {

int LayoutSignText(const assets::FontView &font, const char *text, draw2d::CanvasText &out) {
    // game.bb:2107: Text(256, 256, number, True, True). The cell row starts at (256 - StringWidth / 2, 256 - FontHeight
    // / 2) with Blitz's integer division; the canvas is the 512 x 512 area that CopyRect takes (2109).
    return draw2d::LayoutCanvasText(font, text, kSignTextX, kSignTextY, true, true, kSignCanvasSize, kSignCanvasSize,
                                    out);
}

scene::EntityId CreateFloorSign(scene::Scene &scene, const SignResources &resources, int floornum,
                                const draw2d::CanvasText *text) {
    if (!FloorHasSign(floornum) || !resources.Ready()) { // game.bb:2056
        return scene::kNoEntity;
    }
    const scene::EntityId sign = scene.CreateModel(resources.cube); // game.bb:2100 CreateCube
    if (sign == scene::kNoEntity) {
        return sign;
    }
    scene.ScaleEntity(sign, kSignScale, kSignScale, kSignScale); // game.bb:2101
    scene.EntityTexture(sign, resources.texture);                // game.bb:2111
    const SignPlacement p = PlaceSign(floornum);
    scene.PositionEntity(sign, p.x, p.y, p.z); // game.bb:2113-2117
    scene.SetCanvasText(sign, text);           // game.bb:2104-2109 (Text and CopyRect), kept as glyph quads
    return sign;
}

} // namespace game
