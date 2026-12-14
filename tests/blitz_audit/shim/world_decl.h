// The class World of reference/blitz3d/blitz3d/world.h without its rendering members (they need DirectX types).
// The member functions come from the unmodified text of world.cpp (see run_collision_audit.py).
#ifndef BLITZ_AUDIT_WORLD_DECL_H
#define BLITZ_AUDIT_WORLD_DECL_H

#include "object.h"

class World {
  public:
    enum { COLLISION_METHOD_SPHERE = 1, COLLISION_METHOD_POLYGON = 2, COLLISION_METHOD_BOX = 3 };
    enum { COLLISION_RESPONSE_NONE = 0, COLLISION_RESPONSE_STOP = 1, COLLISION_RESPONSE_SLIDE = 2, COLLISION_RESPONSE_SLIDEXZ = 3 };

    void clearCollisions();
    void addCollision(int src_type, int dest_type, int method, int response);
    void update(float elapsed);
    bool checkLOS(Object *src, Object *dest);
    bool hitTest(const Line &line, float radius, Object *obj, const Transform &tf, int method, Collision *curr_coll);
    Object *traceRay(const Line &line, float radius, ObjCollision *curr_coll);

  private:
    struct CollInfo {
        int dst_type, method, response;
    };
    vector<CollInfo> _collInfo[1000];
    vector<Object *> _objsByType[1000];
    void collide(Object *src);
};

#endif
