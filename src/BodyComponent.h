#pragma once
#include "Component.h"

class b2Body;
class b2World;

class BodyComponent : public Component {
public:
    enum class Motion { Static, Player, Creature, Pushable };
    static constexpr float pixelsPerMeter = 40.0f;

    BodyComponent(GameObject& owner, double x, double y, double width = 28,
        double height = 28, double vx = 0, double vy = 0, double angle = 0, bool solid = false)
        : Component(owner), width(width), height(height), solid(solid),
          _x(x), _y(y), _vx(vx), _vy(vy), _angle(angle) {}
    ~BodyComponent() override;
    BodyComponent(const BodyComponent&) = delete;
    BodyComponent& operator=(const BodyComponent&) = delete;

    void attachCollider(b2World& world, Motion motion);
    void syncFromPhysics();
    b2Body* physicsBody() const { return _physicsBody; }
    void setPosition(double x, double y);
    void setVelocity(double vx, double vy) { _vx=vx; _vy=vy; }
    double x() const { return _x; }
    double y() const { return _y; }
    double vx() const { return _vx; }
    double vy() const { return _vy; }
    double angle() const { return _angle; }
    double centerX() const { return _x + width / 2; }
    double centerY() const { return _y + height / 2; }
    void update() override;
    void draw() override {}
    int updateOrder() const override { return 20; }
    double width, height;
    bool solid;
private:
    double _x, _y, _vx, _vy, _angle;
    b2Body* _physicsBody = nullptr;
    Motion _motion = Motion::Static;
};
