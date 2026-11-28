#include "BodyComponent.h"
#include "BehaviorComponents.h"
#include "Engine.h"
#include <box2d/box2d.h>
#include <cstdint>

namespace {
constexpr float pixelsPerMeter = 40.0f;
}

BodyComponent::~BodyComponent() {
    if (_physicsBody) _physicsBody->GetWorld()->DestroyBody(_physicsBody);
}

void BodyComponent::attachCollider(b2World& world, Motion motion) {
    _motion=motion;
    // SDL uses a corner in pixels. Box2D uses the center in meters and an angle in radians.
    b2BodyDef definition;
    definition.type = motion == Motion::Static ? b2_staticBody : b2_dynamicBody;
    definition.position.Set(centerX()/pixelsPerMeter,centerY()/pixelsPerMeter);
    definition.angle = angle()*b2_pi/180.0;
    definition.linearVelocity.Set(vx()/pixelsPerMeter,vy()/pixelsPerMeter);
    definition.fixedRotation = true;
    if (motion == Motion::Pushable) definition.linearDamping = 10.0f;
    definition.userData.pointer = reinterpret_cast<std::uintptr_t>(&parent());
    _physicsBody = world.CreateBody(&definition);

    b2PolygonShape shape;
    shape.SetAsBox(width/(2*pixelsPerMeter),height/(2*pixelsPerMeter));
    b2FixtureDef fixture;
    fixture.shape = &shape;
    fixture.friction = 0.0f;
    // The player can push crates. Moving creatures are harder to displace from their routes.
    switch (motion) {
        case Motion::Static: fixture.density = 0.0f; break;
        case Motion::Player: fixture.density = 4.0f; break;
        case Motion::Creature: fixture.density = 40.0f; break;
        case Motion::Pushable: fixture.density = 1.0f; break;
    }
    _physicsBody->CreateFixture(&fixture);
}

void BodyComponent::setPosition(double x, double y) {
    _x=x; _y=y;
    if (_physicsBody) {
        b2Vec2 center;
        center.Set(centerX()/pixelsPerMeter,centerY()/pixelsPerMeter);
        _physicsBody->SetTransform(center,_physicsBody->GetAngle());
    }
}

void BodyComponent::syncFromPhysics() {
    if (!_physicsBody || _motion == Motion::Static) return;
    const auto position = _physicsBody->GetPosition();
    const auto velocity = _physicsBody->GetLinearVelocity();
    _x=static_cast<double>(position.x)*pixelsPerMeter-width/2;
    _y=static_cast<double>(position.y)*pixelsPerMeter-height/2;
    _angle=static_cast<double>(_physicsBody->GetAngle())*180.0/b2_pi;
    setVelocity(static_cast<double>(velocity.x)*pixelsPerMeter,static_cast<double>(velocity.y)*pixelsPerMeter);
}

void BodyComponent::update() {
    if (auto* item = parent().get<CarryableComponent>(); item && item->carried) return;
    if (!_physicsBody) {
        setPosition(x()+vx()*Engine::physicsStep,y()+vy()*Engine::physicsStep);
        return;
    }
    if (_motion == Motion::Creature) {
        // A settled creature stays at its target when the player walks into it.
        _physicsBody->SetType(vx() == 0 && vy() == 0 ? b2_staticBody : b2_dynamicBody);
    }
    if (_motion == Motion::Player || _motion == Motion::Creature) {
        b2Vec2 velocity;
        velocity.Set(vx()/pixelsPerMeter,vy()/pixelsPerMeter);
        _physicsBody->SetLinearVelocity(velocity);
    }
}
