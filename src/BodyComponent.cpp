#include "BodyComponent.h"
#include "BehaviorComponents.h"
#include "ControllerComponent.h"
#include "Engine.h"
#include <box2d/box2d.h>
#include <cmath>
#include <cstdint>

namespace {
constexpr float pixelsPerMeter = 40.0f;
}

BodyComponent::~BodyComponent() {
    if (_physicsBody) _physicsBody->GetWorld()->DestroyBody(_physicsBody);
}

void BodyComponent::attachStaticCollider(b2World& world) {
    // SDL uses a corner in pixels. Box2D uses the center in meters and an angle in radians.
    b2BodyDef definition;
    definition.type = b2_staticBody;
    definition.position.Set(centerX()/pixelsPerMeter,centerY()/pixelsPerMeter);
    definition.angle = angle()*b2_pi/180.0;
    definition.userData.pointer = reinterpret_cast<std::uintptr_t>(&parent());
    _physicsBody = world.CreateBody(&definition);

    b2PolygonShape shape;
    shape.SetAsBox(width/(2*pixelsPerMeter),height/(2*pixelsPerMeter));
    _physicsBody->CreateFixture(&shape,0.0f);
}

void BodyComponent::update() {
    if (auto* item = parent().get<CarryableComponent>(); item && item->carried) return;
    double dx = vx()*Engine::deltaTime, dy = vy()*Engine::deltaTime;
    int steps = std::max(1,static_cast<int>(std::ceil(std::max(std::abs(dx),std::abs(dy))/4.0)));
    for (int i=0; i<steps; ++i)
        Engine::move(*this,dx/steps,dy/steps,parent().get<ControllerComponent>() != nullptr);
}
