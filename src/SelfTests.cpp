#include "BehaviorComponents.h"
#include "BodyComponent.h"
#include "ComponentFactory.h"
#include "ControllerComponent.h"
#include "Engine.h"
#include "Input.h"
#include "SpriteComponent.h"
#include "Textures.h"
#include <SDL2/SDL.h>
#include <box2d/box2d.h>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
int checks=0;
void check(bool condition, const std::string& description) {
    if (!condition) throw std::runtime_error("TEST FAILED: "+description);
    ++checks; std::cout << "PASS " << description << '\n';
}
void testTextures() {
    bool loaded=true;
    for (const auto* name : {"player","slime","creature","crate","wall","pump",
                             "valve","part","coal","heater","furnace","puddle"})
        loaded=loaded && Textures::get(name);
    check(loaded,"all scene textures load from BMP files by name");
    check(!Textures::get("missing_texture"),"unknown texture lookup returns null");

    auto directory=std::filesystem::temp_directory_path()/
        ("dungeon-texture-test-"+std::to_string(SDL_GetPerformanceCounter()));
    if (!std::filesystem::create_directory(directory)) throw std::runtime_error("Cannot create texture test folder");
    auto rejects=[&](const std::filesystem::path& path, const std::string& message) {
        bool rejected=false;
        try { Textures::loadFolder(path.string()); }
        catch (const std::runtime_error& error) {
            rejected=std::string(error.what()).find(message) != std::string::npos;
        }
        check(rejected,message);
    };
    auto* playerTexture=Textures::get("player");
    rejects(directory/"missing","Texture folder not found");
    rejects(directory,"No BMP textures found");
    auto broken=directory/"broken.bmp";
    std::ofstream(broken) << "not a BMP";
    rejects(directory,"Cannot load texture");
    check(Textures::get("player")==playerTexture,"failed asset load preserves existing textures");
    std::filesystem::remove(broken);

    std::filesystem::copy_file(std::filesystem::path(Engine::dataPath)/"textures/player.bmp",directory/"renamed.bmp");
    std::ofstream(directory/"notes.txt") << "Non-image files are ignored.";
    Textures::loadFolder(directory.string());
    check(Textures::get("renamed") && !Textures::get("player") && !Textures::get("notes"),
          "folder discovery uses filenames and ignores non-BMP files");
    Textures::loadFolder(Engine::dataPath+"/textures");
    std::filesystem::remove(directory/"renamed.bmp");
    std::filesystem::remove(directory/"notes.txt");
    std::filesystem::remove(directory);

    bool rejected=false;
    try {
        auto object=ComponentFactory().fromString(
            "<GameObject id='missing_sprite'><BodyComponent/><SpriteComponent textureKey='missing_texture'/></GameObject>");
        object->initialize();
    } catch (const std::runtime_error& error) {
        rejected=std::string(error.what())=="Unknown texture: missing_texture";
    }
    check(rejected,"sprite initialization reports a missing asset name");
}
void tick(std::set<SDL_Keycode> keys={}, int frames=1, double seconds=1.0/60.0) {
    const std::set<SDL_Keycode> all{SDLK_w,SDLK_a,SDLK_s,SDLK_d,SDLK_e,SDLK_SPACE,SDLK_r,SDLK_m,
                                 SDLK_f,SDLK_n,SDLK_BACKSPACE};
    for (int i=0;i<frames;++i) {
        Input::beginFrame();
        for (auto key : all) {
            SDL_Event event{}; event.type=keys.count(key)?SDL_KEYDOWN:SDL_KEYUP;
            event.key.keysym.sym=key; Input::processEvent(event);
        }
        Engine::step(seconds);
    }
}
BodyComponent& body(const std::string& id) {
    auto* object=Engine::find(id);
    if (!object || !object->get<BodyComponent>()) throw std::runtime_error("Missing body: "+id);
    return *object->get<BodyComponent>();
}
void use(SDL_Keycode key) { tick(); tick({key}); tick(); }
void navigate(double x,double y,bool waitForFollower=false) {
    for (int frame=0;frame<2500;++frame) {
        auto& player=body("player");
        if (std::hypot(player.centerX()-x,player.centerY()-y)<5) { tick(); return; }
        auto path=Engine::pathTo(player,x,y);
        if (path.empty()) throw std::runtime_error("No player route");
        auto [tx,ty]=path.front();
        std::set<SDL_Keycode> keys;
        if (tx-player.centerX()>1.5) keys.insert(SDLK_d);
        if (tx-player.centerX()<-1.5) keys.insert(SDLK_a);
        if (ty-player.centerY()>1.5) keys.insert(SDLK_s);
        if (ty-player.centerY()<-1.5) keys.insert(SDLK_w);
        tick(keys);
        if (waitForFollower) tick();
    }
    auto& p=body("player");
    throw std::runtime_error("Player stuck at "+std::to_string(p.centerX())+","+std::to_string(p.centerY())+
                             " going to "+std::to_string(x)+","+std::to_string(y));
}
void capture(const std::string& directory,const std::string& name) {
    if (!directory.empty()) Engine::capture(directory+"/"+name+".bmp");
}
void testRoomColliders(const std::string& room) {
    auto* corner = body("wall_0_0").physicsBody();
    auto* fixture = corner ? corner->GetFixtureList() : nullptr;
    check(fixture && fixture->TestPoint({0.5f,0.5f}) && !fixture->TestPoint({1.25f,0.5f}),
          room+" wall fixture matches its pixel bounds");

    const auto* world = corner->GetWorld();
    int bodyCount = 0;
    bool wallsRegistered = true;
    for (const auto& object : Engine::objects()) {
        auto* collider = object->get<BodyComponent>()->physicsBody();
        if (collider) ++bodyCount;
        if (object->id.rfind("wall_",0) == 0) {
            wallsRegistered = wallsRegistered && collider && collider->GetWorld() == world &&
                collider->GetType() == b2_staticBody && collider->GetFixtureList() &&
                reinterpret_cast<GameObject*>(collider->GetUserData().pointer) == object.get();
        }
    }
    check(wallsRegistered && world->GetBodyCount() == bodyCount && world->GetGravity().LengthSquared() == 0.0f,
          room+" has one Box2D world with static walls linked to their game objects");
    for (const auto* id : {"player","crate"}) {
        auto* collider = body(id).physicsBody();
        check(collider && collider->GetWorld() == world && collider->GetType() == b2_dynamicBody &&
              reinterpret_cast<GameObject*>(collider->GetUserData().pointer) == Engine::find(id),
              room+" has a dynamic Box2D body for "+id);
    }
}
void testView(const std::string& captures) {
    View view{40,144,800,480};
    auto point=view.worldToScreen(400,240);
    check(point.x==440 && point.y==384,"view center maps to the center of its screen area");
    view.follow(520,300,1040,600);
    point=view.worldToScreen(532,316);
    check(point.x==452 && point.y==400,"world points move relative to the view center");
    check(view.screenToWorld(point.x,point.y)==std::pair<double,double>{532,316},
          "screen points map back to world coordinates with the camera scrolled");
    view.follow(0,0,1040,600);
    check(view.centerX==400 && view.centerY==240,"view stops at the left and top room edges");
    view.follow(1040,600,1040,600);
    check(view.centerX==640 && view.centerY==360,"view stops at the right and bottom room edges");

    auto& player=body("player");
    player.setPosition(586,286);
    tick();
    Engine::minimap=true;
    capture(captures,"view_before");
    double centerX=Engine::view.centerX, centerY=Engine::view.centerY;
    tick({SDLK_d,SDLK_s},10);
    check(Engine::view.centerX>centerX && Engine::view.centerY>centerY &&
          Engine::view.centerX==player.centerX() && Engine::view.centerY==player.centerY(),
          "view follows player movement on both axes");
    capture(captures,"view_after");
    double x=player.x(), y=player.y();
    Engine::render();
    check(player.x()==x && player.y()==y,"rendering through the view preserves world positions");
    Engine::minimap=false;
    use(SDLK_r);
    check(Engine::view.centerX==400 && Engine::view.centerY==360 && body("player").x()==86 && body("player").y()==446,
          "room restart resets the player and view");
    testRoomColliders("Restarted pump room");
}

void testMovementTiming() {
    for (int fps : {1,15,30,60,144}) {
        Engine::loadRoom(0);
        double startX=body("player").x();
        tick({SDLK_d},fps,1.0/fps);
        check(std::abs(body("player").x()-startX-180)<0.001,
              "player moves 180 pixels in one second at "+std::to_string(fps)+" FPS");
    }
    Engine::loadRoom(0);
}

void testInteractionBetweenPhysicsTicks() {
    auto& player=body("player");
    player.setPosition(312,366);
    double y=player.y();
    tick({SDLK_s,SDLK_e},1,Engine::physicsStep/2);
    check(player.y() == y && Engine::find("diversion_puddle"),
          "valves respond to key presses on frames without a physics tick");
    tick({SDLK_s,SDLK_e},1,Engine::physicsStep/2);
    check(player.y() > y && Engine::find("diversion_puddle"),
          "elapsed time accumulates for the next physics tick and held E does not toggle again");
    Engine::loadRoom(0);
}

void aimAt(double worldX, double worldY) {
    const auto point=Engine::view.worldToScreen(worldX,worldY);
    SDL_Event motion{};
    motion.type=SDL_MOUSEMOTION;
    motion.motion.x=point.x;
    motion.motion.y=point.y;
    Input::processEvent(motion);
}

void leaveWindow() {
    SDL_Event leave{};
    leave.type=SDL_WINDOWEVENT;
    leave.window.event=SDL_WINDOWEVENT_LEAVE;
    Input::processEvent(leave);
}

void testRaycastPush(const std::string& captures) {
    body("player").setPosition(606,286);
    auto& crate=body("crate");
    crate.setPosition(674,284);
    tick();
    double crateX=crate.x();

    aimAt(650,300);
    capture(captures,"ray_clear");
    use(SDLK_f);
    check(crate.x()==crateX,"a ray that ends before the crate cannot push it");

    aimAt(1005,300);
    leaveWindow();
    use(SDLK_f);
    check(crate.x()==crateX,"leaving the window clears the last mouse aim");

    aimAt(1005,300);
    capture(captures,"ray_hits_crate");
    tick({SDLK_f},1,Engine::physicsStep/2);
    check(crate.x()==crateX,"the crate waits for the next physics tick before moving");
    tick({SDLK_f},1,Engine::physicsStep/2);
    check(crate.x()>crateX && crate.vx()>0 && std::abs(crate.vy())<0.001,
          "the nearest crate gets pushed toward the cursor even when the camera is scrolled");
    double pushSpeed=crate.vx();
    tick({SDLK_f});
    check(crate.vx()<pushSpeed,"holding F does not keep applying force");

    Engine::loadRoom(0);
    body("player").setPosition(406,406);
    auto& blockedCrate=body("crate");
    blockedCrate.setPosition(544,404);
    tick();
    crateX=blockedCrate.x();
    aimAt(560,420);
    capture(captures,"ray_hits_wall");
    use(SDLK_f);
    check(blockedCrate.x()==crateX,"a wall blocks a push aimed at a crate behind it");

    leaveWindow();
    Engine::loadRoom(0);
}

void testRuntimeCrates(const std::string& captures) {
    auto& player=body("player");
    auto& roomCrate=body("crate");
    player.setPosition(606,286);
    roomCrate.setPosition(804,284);
    tick();
    const auto* world=roomCrate.physicsBody()->GetWorld();
    const int roomBodies=world->GetBodyCount();

    use(SDLK_n);
    check(world->GetBodyCount()==roomBodies,"placing a crate requires a cursor inside the room");
    aimAt(500,260); use(SDLK_n);
    aimAt(620,300); use(SDLK_n);
    check(world->GetBodyCount()==roomBodies,"walls and the player block crate placement");

    aimAt(690,300); tick({SDLK_n});
    auto* first=Engine::find("spawned_crate_1");
    check(first && first->get<SpriteComponent>() && first->get<PushableComponent>(),
          "N creates a crate with a sprite and pushable behavior");
    auto& firstBody=body("spawned_crate_1");
    auto* firstPhysics=firstBody.physicsBody();
    check(std::abs(firstBody.centerX()-690)<0.001 && std::abs(firstBody.centerY()-300)<0.001 &&
          firstPhysics && firstPhysics->GetType()==b2_dynamicBody &&
          reinterpret_cast<GameObject*>(firstPhysics->GetUserData().pointer)==first &&
          world->GetBodyCount()==roomBodies+1,"the new crate has a linked Box2D body at the scrolled cursor");

    aimAt(750,300); tick({SDLK_n},5);
    check(world->GetBodyCount()==roomBodies+1,"holding N does not place another crate");
    aimAt(700,300); use(SDLK_n);
    check(world->GetBodyCount()==roomBodies+1,"a placed crate blocks overlapping placement");
    aimAt(750,300); use(SDLK_n);
    check(Engine::find("spawned_crate_2") && world->GetBodyCount()==roomBodies+2,
          "a second crate can be placed in open space");
    capture(captures,"runtime_crates");

    use(SDLK_BACKSPACE);
    check(!Engine::find("spawned_crate_2") && Engine::find("spawned_crate_1") &&
          world->GetBodyCount()==roomBodies+1,"Backspace removes the latest crate and its Box2D body");
    use(SDLK_BACKSPACE); use(SDLK_BACKSPACE);
    check(!Engine::find("spawned_crate_1") && Engine::find("crate") && world->GetBodyCount()==roomBodies,
          "Backspace leaves the room's original crate in place");

    double roomCrateX=roomCrate.x();
    aimAt(840,300); use(SDLK_f);
    check(roomCrate.x()>roomCrateX,"raycasts reach the original crate through the vacated space");
    tick({SDLK_d},60);
    check(player.centerX()>780,"the player can walk through the space left by both removed crates");

    aimAt(800,360); use(SDLK_n);
    check(Engine::find("spawned_crate_3"),"crate placement still works after removal");
    use(SDLK_r);
    check(!Engine::find("spawned_crate_3") && body("crate").physicsBody()->GetWorld()->GetBodyCount()==roomBodies,
          "restarting the room clears spawned crates and their bodies");
    leaveWindow();
    Engine::loadRoom(0);
}
}

int runSelfTests(const std::string& captures) {
    if (!captures.empty()) std::filesystem::create_directories(captures);
    testTextures();
    testRoomColliders("Pump room");
    testView(captures);
    testMovementTiming();
    testInteractionBetweenPhysicsTicks();
    testRaycastPush(captures);
    testRuntimeCrates(captures);
    ComponentFactory factory;
    auto object=factory.fromString("<GameObject id='sample'><BodyComponent x='3' y='4' vx='5' vy='6' angle='15'/></GameObject>");
    auto* b=object->get<BodyComponent>();
    check(b && &b->parent()==object.get() && !object->get<ControllerComponent>(),"component lookup and parent reference");
    check(b->vx()==5 && b->vy()==6 && b->angle()==15,"XML body velocity and angle");
    object->update();
    check(std::abs(b->x()-(3+5.0/60))<0.0001 && std::abs(b->y()-(4+6.0/60))<0.0001,
          "BodyComponent integrates both velocity axes for objects without colliders");
    for (const std::string invalid : {
        "<GameObject id='bad'><Unknown/></GameObject>",
        "<GameObject id='bad'><BodyComponent width='-2'/></GameObject>",
        "<GameObject id='bad'><BodyComponent/><BodyComponent/></GameObject>",
        "<GameObject id='bad'><BodyComponent x='oops'/></GameObject>",
        "<GameObject>"}) {
        bool rejected=false;
        try { factory.fromString(invalid); } catch (const std::runtime_error&) { rejected=true; }
        check(rejected,"invalid XML or component data rejected");
    }
    double x=body("player").x(),y=body("player").y();
    tick({SDLK_d,SDLK_s});
    check(std::abs(std::hypot(body("player").x()-x,body("player").y()-y)-3)<0.001,
          "diagonal movement normalized to straight movement speed");
    tick();
    x=body("player").x(); tick({},10);
    check(body("player").x()==x,"release stops movement");
    SDL_Event focus{}; focus.type=SDL_WINDOWEVENT; focus.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    tick({SDLK_d}); Input::processEvent(focus);
    check(!Input::isKeyDown(SDLK_d),"focus loss clears held keys");
    use(SDLK_m); check(Engine::minimap,"minimap toggles on");
    tick({SDLK_m},5); check(!Engine::minimap,"held toggle key fires once");
    tick();
    Engine::loadRoom(0); Engine::minimap=false;
    capture(captures,"pump_room");
    check(Engine::find("leak_puddle") && !Engine::find("diversion_puddle"),"initial puddles match XML valves");
    auto* valve=Engine::find("diversion_valve")->get<ValveComponent>();
    valve->toggle(); Engine::flushObjects();
    check(Engine::find("diversion_puddle")!=nullptr,"valve dynamically creates a composed puddle");
    valve->toggle(); Engine::flushObjects();
    check(!Engine::find("diversion_puddle"),"valve dynamically deletes puddle");
    Engine::loadRoom(0);
    tick({SDLK_a},120);
    check(body("player").x()>=40,"player cannot pass through outer wall");
    auto& slimeBody=body("slime");
    auto& playerBody=body("player");
    double slimeX=slimeBody.x();
    double playerStartX=slimeX-playerBody.width-16;
    playerBody.setPosition(playerStartX,slimeBody.y());
    tick({SDLK_d},120);
    check(playerBody.x()>playerStartX && playerBody.x()+playerBody.width<=slimeBody.x() &&
          std::abs(slimeBody.x()-slimeX)<0.001 && Engine::stationBlocked(body("pump")),
          "walking into a settled slime cannot push it away from the pump");
    Engine::loadRoom(0);
    navigate(220,140); use(SDLK_SPACE);
    check(Engine::heldItem=="part","Space picks up the pump part");
    x=body("player").x(); tick({SDLK_d},5);
    check(body("player").x()>x && Engine::heldItem=="part" &&
          std::abs(body("part").centerX()-body("player").centerX())<0.001,"carried item follows a moving player");
    use(SDLK_SPACE); check(Engine::heldItem.empty(),"Space drops the item in free space");
    use(SDLK_SPACE); check(Engine::heldItem=="part","dropped item can be picked up again");
    navigate(340,380);
    x=body("player").x(); tick({SDLK_d,SDLK_e}); tick();
    check(Engine::find("diversion_puddle")!=nullptr && body("player").x()>x,
          "player moves and interacts with a valve in the same frame");
    navigate(420,460);
    double crateX=body("crate").x();
    tick({SDLK_d},60); tick();
    check(body("crate").x()>crateX && body("player").centerX()>520,"walking pushes crate and clears corridor");
    navigate(660,380); use(SDLK_e);
    check(!Engine::find("leak_puddle"),"E closes original leak");
    tick({},1400);
    auto* slime=Engine::find("slime")->get<SlimeBehaviorComponent>();
    check(slime->targetId=="diversion_puddle" && slime->state==CreatureState::Settled,
          "slime navigates through cleared corridor to active puddle");
    navigate(860,200); use(SDLK_e);
    check(Engine::waterRestored && !Engine::find("part") && Engine::heldItem.empty(),"pump repair consumes correct item and restores water");
    capture(captures,"pump_repaired");
    aimAt(920,240); use(SDLK_n);
    check(Engine::find("spawned_crate_1"),"a crate can be placed in the repaired pump room");
    leaveWindow();
    use(SDLK_e);
    check(Engine::currentRoom==1 && Engine::waterRestored,"repaired pump unlocks forge and preserves cooling");
    check(!Engine::find("spawned_crate_1"),"entering the forge clears crates spawned in the pump room");
    check(Engine::view.centerX==400 && Engine::view.centerY==360,"room transition resets the view to the new player");
    testRoomColliders("Forge room");
    check(Engine::stationBlocked(body("furnace")),"forge creature initially blocks furnace controls");
    tick({SDLK_d},165); tick();
    navigate(700,460); use(SDLK_SPACE);
    check(Engine::heldItem=="coal","player collects coal in forge");
    navigate(740,300,true); tick({},60);
    check(Engine::find("forge_creature")->get<HeatSeekingComponent>()->targetId=="coal",
          "forge creature detects and follows carried coal");
    navigate(260,280,true); use(SDLK_e);
    check(Engine::find("heater")->get<HeatSourceComponent>()->active,"carried coal lights alternate heater");
    tick({},900);
    auto* creature=Engine::find("forge_creature")->get<HeatSeekingComponent>();
    check(creature->targetId=="heater" && creature->state==CreatureState::Settled,"forge creature settles at active heater");
    Engine::minimap=true;
    capture(captures,"forge_room");
    navigate(860,200);
    check(creature->targetId=="heater" && !Engine::stationBlocked(body("furnace")),"heater keeps creature occupied when player leaves");
    use(SDLK_e);
    check(Engine::won && !Engine::find("coal"),"forge repair consumes coal and passes inspection");
    Engine::minimap=false;
    capture(captures,"inspection_passed");
    use(SDLK_r);
    check(Engine::currentRoom==0 && !Engine::won && !Engine::waterRestored && Engine::heldItem.empty(),"R restarts after winning and resets progress");
    check(Engine::view.centerX==400 && Engine::view.centerY==360,"restart after winning resets the view");
    std::cout << "All " << checks << " checks passed.\n";
    return 0;
}
