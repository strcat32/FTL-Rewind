#include "Global.h"
#include "Rewind.h"

#include <cmath>
#include <cstring>
#include <vector>

// Game logic that FTL runs while drawing. In vanilla FTL every frame has one logic update and one drawing pass, both
// advanced by the frame's time, so it makes no difference where such logic sits. With the fixed tick a frame has
// none, one or several ticks: this logic must run once per tick instead, and drawing must not change it.
//
// The jump: ShipManager::OnRender advances jumpAnimation. For the player's ship it also ends the jump once the
// animation is done: bJumping goes off after the arrival leg, and the animation stops. The logic waits for it:
// CommandGui::IsJumpComplete lands the ship at the new beacon when the departure leg is done.
//
// Where a weapon fires from:
// - Its place on the ship: ShipManager::RenderWeapons gives every weapon its mount (by slot) and the ship's corner as
//   it draws them. A weapon not drawn since it was bought, moved or the run began would fire from nowhere in
//   particular, so the same assignment follows every tick.
// - The firing point: WeaponAnimation::OnRender (and RenderChargeBar) work out fireMountVector, from the mount to the
//   barrel, and the logic adds it to the mount's position when the weapon fires (GetFireLocation). It depends only on
//   the weapon's data, so it is worked out the same way whenever the logic asks.
//
// A stunned or hacked drone: SpaceDrone::OnRender points it where the stun has turned it (aimingAngle = hackAngle),
// and once it recovers the logic aims on from there. The same follows every tick.
//
// A boarding pod: BoarderPodDrone::RenderDrone turns it to its course (aimingAngle, lastAimingAngle). A recording that
// draws some frames has the angle; a playback without drawing wouldn't. The same follows every tick.
//
// The low-end mode (FTL's "dynamic backgrounds" off, settings.ini's lowend) would change a run in two places:
// - SpaceManager::OnLoop doesn't move a nebula's clouds with it (OnLoopNebulas, which asks the generators): the logic
//   runs without the option, whatever the player has set. Only the drawing sees it.
// - SpaceManager::OnRenderBackground draws one still image for a storm, a nebula, an asteroid field, a sun or a pulsar
//   with it, and forgets the beacon's planet as it does (currentPlanet.tex). The next beacon's planet is picked again
//   while it is the one before (SwitchPlanet), so the numbers asked for there would depend on the option, and on
//   whether a frame was drawn at all. Drawing leaves the planet as the ticks had it.
// A demo of before 0.70 recorded with the option on plays as FTL played it then (Input::LowEnd): the clouds stand
// still, and the planet is forgotten by the tick, as every drawn frame of the recording did it.
namespace Rewind
{
    namespace RenderLogic
    {
        // As WeaponAnimation::OnRender does it: the fire point minus the mount point, both mirrored across the scaled
        // frame for a mirrored weapon, then turned a quarter for a rotated one.
        static void UpdateFireMountVector(WeaponAnimation *weapon)
        {
            int width = (int)((float)weapon->anim.info.frameWidth * weapon->anim.fScale);
            Point fire = weapon->fireLocation;
            Point mount = weapon->mountPoint;
            if (weapon->bMirrored)
            {
                fire.x = width - fire.x;
                mount.x = width - mount.x;
            }
            int x = fire.x - mount.x;
            int y = fire.y - mount.y;
            weapon->fireMountVector = weapon->bRotation ? Point(-y, x) : Point(x, y);
        }

        static void StepJump(ShipManager *ship)
        {
            AnimationTracker &jump = ship->jumpAnimation;
            jump.Update();
            if (jump.done && ship->iShipId == 0)
            {
                if (jump.reverse) ship->bJumping = false;
                jump.Stop(true);
            }
        }

        static const int WEAPON_SYSTEM = 3;
        static const int ARTILLERY_SYSTEM = 11;

        // The weapons ShipManager::RenderWeapons mounts: the weapon system's in slots 0 to 3, then the artillery.
        static std::vector<ProjectileFactory *> Mountable(ShipManager *ship)
        {
            std::vector<ProjectileFactory *> weapons;
            if (ship->systemKey[WEAPON_SYSTEM] != -1 && ship->weaponSystem) weapons = ship->weaponSystem->weapons;
            while (weapons.size() < 4) weapons.push_back(nullptr);
            if (ship->systemKey[ARTILLERY_SYSTEM] != -1)
            {
                for (ArtillerySystem *artillery : ship->artillerySystems) weapons.push_back(artillery->GetWeapon());
            }
            return weapons;
        }

        static void MountWeapons(ShipManager *ship)
        {
            std::vector<ProjectileFactory *> weapons = Mountable(ship);
            Point corner = ship->ship.GetShipCorner();
            for (int slot = 0; slot < (int)weapons.size(); ++slot)
            {
                ProjectileFactory *weapon = weapons[slot];
                if (!weapon) continue;
                weapon->localPosition = corner;
                // What ProjectileFactory::SetMount does. (The function list declares its argument as a pointer, but
                // FTL takes the mount by value, so it isn't called through that declaration.)
                WeaponMount mount = ship->ship.GetWeaponMount(slot);
                weapon->mount = mount;
                weapon->weaponVisual.SetMount(mount);
            }
        }

        static void AfterTick(ShipManager *ship)
        {
            if (!ship) return;
            StepJump(ship);
            MountWeapons(ship);
        }

        // A weapon's mount as the ticks left it, put back after drawing: an input since the tick (a weapon moved to
        // another slot) would otherwise have it mounted by the draw alone. These are the fields
        // ProjectileFactory::SetMount and WeaponAnimation::SetMount write.
        struct Mounted
        {
            ProjectileFactory *weapon;
            Point localPosition;
            WeaponMount mount;
            bool mirrored;
            bool rotated;
            Point renderPoint;
            int slideDirection;
            WeaponMount visualMount;
        };

        static std::vector<Mounted> KeepMounts(ShipManager *ship)
        {
            std::vector<Mounted> kept;
            for (ProjectileFactory *weapon : Mountable(ship))
            {
                if (!weapon) continue;
                WeaponAnimation &visual = weapon->weaponVisual;
                kept.push_back({weapon, weapon->localPosition, weapon->mount, visual.bMirrored, visual.bRotation,
                                visual.renderPoint, visual.slideDirection, visual.mount});
            }
            return kept;
        }

        static void RestoreMounts(const std::vector<Mounted> &kept)
        {
            for (const Mounted &m : kept)
            {
                WeaponAnimation &visual = m.weapon->weaponVisual;
                m.weapon->localPosition = m.localPosition;
                m.weapon->mount = m.mount;
                visual.bMirrored = m.mirrored;
                visual.bRotation = m.rotated;
                visual.renderPoint = m.renderPoint;
                visual.slideDirection = m.slideDirection;
                visual.mount = m.visualMount;
            }
        }

        // As SpaceDrone::OnRender does it, for every drone it would draw.
        static void AimStunnedDrones(SpaceManager &space)
        {
            for (SpaceDrone *drone : space.drones)
            {
                if (drone && drone->GetDeployed() && !drone->bDead && drone->GetStunned()) drone->aimingAngle = drone->hackAngle;
            }
        }

        // As BoarderPodDrone::RenderDrone does it (after SpaceDrone::OnRender): a boarding pod is turned to its course in
        // whole degrees, or to its stun angle, and keeps the last angle while unpowered. The same float steps as FTL's
        // (SSE; its acosf goes to the same musl acos as ours).
        static void AimBoardingPods(SpaceManager &space)
        {
            for (SpaceDrone *drone : space.drones)
            {
                if (!drone || drone->type != 4) continue;   // a boarding drone (its type: 4)
                BoarderPodDrone *pod = (BoarderPodDrone *)drone;
                if (pod->bDeliveredDrone || pod->diedInSpace) continue;
                Pointf course = pod->speedVector.Normalize();
                float degrees = (float)std::acos((double)course.x);
                degrees = degrees * 180.f;
                degrees = degrees / 3.14159274f;
                int angle = (int)degrees;
                if (course.y < 0.f) angle = -angle;
                if (pod->GetStunned()) angle = (int)pod->hackAngle;
                if (pod->poweredLastFrame) pod->lastAimingAngle = (float)angle;
                else angle = (int)pod->lastAimingAngle;
                pod->aimingAngle = (float)angle;
            }
        }

        // The still image FTL's low-end mode draws for the beacon's hazard (null: none), as
        // SpaceManager::OnRenderBackground picks it.
        static GL_Texture *LowEndImage(SpaceManager *space)
        {
            if (space->bStorm) return space->lowendStorm;
            if (space->bNebula) return space->lowendNebula;
            if (space->asteroidGenerator.bRunning) return space->lowendAsteroids;
            if (space->sunLevel) return space->lowendSun;
            if (space->pulsarLevel) return space->lowendPulsar;
            return nullptr;
        }

        // SpaceManager::OnLoop is about to run, without the player's option: what to put back after it.
        bool BeforeSpaceLoop()
        {
            SettingValues *settings = G_->GetSettings();
            const bool players = settings->lowend;
            settings->lowend = Input::LowEnd();
            return players;
        }

        void AfterSpaceLoop(SpaceManager *space, bool players)
        {
            G_->GetSettings()->lowend = players;
            const bool image = LowEndImage(space) != nullptr;
            if (image || space->bNebula) Input::NoteLowEndSite();
            if (image && Input::LowEnd()) space->currentPlanet.tex = nullptr;
        }

        void AfterTick()
        {
            // Only while a run is on: FTL draws the ships only then (the main menu open, CApp::OnRender draws the menu
            // instead). The tick that leaves a run frees the ship's weapons and opens the main menu;
            // world->playerShip still points at the ship after that, until the next run begins. Mounting its weapons
            // then would write into freed memory, every tick in the main menu and the hangar: into the next objects
            // made there (the hangar's ship), and crash a demo watched after a run, or a seek that starts a long demo
            // over. (A run begins, and closes the menu, within one tick: no tick of a run is left out.)
            CApp *app = G_->GetCApp();
            WorldManager *world = G_->GetWorld();
            if (!app || app->menu.bOpen || !world || !world->playerShip) return;
            AfterTick(world->playerShip->shipManager);
            if (world->playerShip->enemyShip) AfterTick(world->playerShip->enemyShip->shipManager);
            AimStunnedDrones(world->space);
            AimBoardingPods(world->space);
        }
    }
}

HOOK_METHOD_PRIORITY(ShipManager, OnRender, -9000, (bool showInterior, bool doorControlMode) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ShipManager::OnRender -> Begin (RewindRenderLogic.cpp)\n")
    if (!Rewind::Tick::Fixed())
    {
        super(showInterior, doorControlMode);
        return;
    }
    // Drawing shows the jump as it is, without moving it on (the ticks do that), and the weapons where the ticks
    // mounted them.
    alignas(AnimationTracker) unsigned char jump[sizeof(AnimationTracker)];
    std::memcpy(jump, &jumpAnimation, sizeof(AnimationTracker));
    bool jumping = bJumping;
    std::vector<Rewind::RenderLogic::Mounted> mounts = Rewind::RenderLogic::KeepMounts(this);
    super(showInterior, doorControlMode);
    std::memcpy(&jumpAnimation, jump, sizeof(AnimationTracker));
    bJumping = jumping;
    Rewind::RenderLogic::RestoreMounts(mounts);
}

HOOK_METHOD_PRIORITY(SpaceManager, OnLoop, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SpaceManager::OnLoop -> Begin (RewindRenderLogic.cpp)\n")
    if (!Rewind::Tick::Fixed())
    {
        super();
        return;
    }
    const bool players = Rewind::RenderLogic::BeforeSpaceLoop();
    super();
    Rewind::RenderLogic::AfterSpaceLoop(this, players);
}

HOOK_METHOD_PRIORITY(SpaceManager, OnRenderBackground, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SpaceManager::OnRenderBackground -> Begin (RewindRenderLogic.cpp)\n")
    GL_Texture *planet = currentPlanet.tex;
    super();
    if (Rewind::Tick::Fixed()) currentPlanet.tex = planet;
}

HOOK_METHOD_PRIORITY(WeaponAnimation, GetFireLocation, -9000, () -> Point)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WeaponAnimation::GetFireLocation -> Begin (RewindRenderLogic.cpp)\n")
    if (Rewind::Tick::Fixed()) Rewind::RenderLogic::UpdateFireMountVector(this);
    return super();
}
