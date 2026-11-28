#include "ControllerComponent.h"
#include "BodyComponent.h"
#include "GameObject.h"
#include "Input.h"
#include <cmath>
#include <stdexcept>

void ControllerComponent::initialize() {
    if (!parent().get<BodyComponent>()) throw std::runtime_error("Controller needs BodyComponent");
}
void ControllerComponent::update() {
    auto* body = parent().get<BodyComponent>();
    double x = (Input::isKeyDown(SDLK_d)||Input::isKeyDown(SDLK_RIGHT))
             - (Input::isKeyDown(SDLK_a)||Input::isKeyDown(SDLK_LEFT));
    double y = (Input::isKeyDown(SDLK_s)||Input::isKeyDown(SDLK_DOWN))
             - (Input::isKeyDown(SDLK_w)||Input::isKeyDown(SDLK_UP));
    double length = std::hypot(x,y);
    body->setVelocity(length ? x/length*speed : 0,length ? y/length*speed : 0);
}
