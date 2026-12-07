# Gripen (Unreal Engine)

Remake of the web game *Gripen E Flygsim* in Unreal Engine 5.7, with real Swedish terrain from Cesium and the same flight model as the original.

**Milestone 1 (this version):** fly the Gripen from Malmen over real terrain. It includes the ported flight model, a green HUD, keyboard and gamepad controls, and take-off and landing. Weapons, missions and the other aircraft come in later milestones.

## What you need

- Unreal Engine **5.7** (5.7.4 works) with Visual Studio 2022 and the "Game development with C++" workload.
- **Cesium for Unreal** plugin, installed into the engine from Fab or the Epic launcher (Library → Fab Library → Cesium for Unreal → Install to Engine 5.7).
- A free **Cesium ion** account (https://ion.cesium.com) for the terrain and satellite imagery.
- Git LFS (`git lfs install`), because maps and models are stored with LFS.

## First-time setup

1. Clone the repo and right-click `Gripen.uproject` → **Generate Visual Studio project files**.
2. Double-click `Gripen.uproject`. Answer **Yes** when it asks to build the Gripen module. If the build fails, open `Gripen.sln` and build `Development Editor`. The error list shows what went wrong.
3. Create the level (one time only, then commit it):
   1. **File → New Level → Empty Open World** (or Basic) and delete the default floor if there is one.
   2. Open **Window → Cesium**. Click **Connect to Cesium ion** and log in.
   3. In the Cesium panel, under *Quick Add*, add **Cesium World Terrain + Bing Maps Aerial imagery**. Also add **Cesium SunSky**.
   4. Leave the georeference origin as it is. The game moves it to the start base automatically.
   5. Save the level as `Content/Maps/Malmen` (the project starts in this map).
4. Press **Play**. You will see "Laddar terräng vid Malmen ..." for a moment while the terrain loads, then you are lined up on runway 14 at Malmen.

To start at another base, use the Play-in-editor command line or open the level with `?base=<id>`:
`escf` Malmen, `essl` Linköping, `essv` Visby, `essp` Norrköping, `eskn` Skavsta, `essb` Bromma, `essa` Arlanda, `esnq` Kiruna, `vsod` Vägbas Söderköping, `vrom` Vägbas Roma, `epwa` Warszawa, `eddb` Berlin, `ekch` Köpenhamn.
You can also pick **Start Base Id** on the aircraft Blueprint (see below).

## Controls (same as the old game)

| Key | Gamepad | Action |
|---|---|---|
| S / W (or ↓ / ↑) | Left stick Y | Pull / push |
| A / D (or ← / →) | Left stick X | Roll |
| Q / E | Right stick X | Rudder |
| R / F, mouse wheel | RT / LT | Throttle (above 85 % lights the afterburner, EBK) |
| Shift+R / Shift+F | | Full EBK / 85 % |
| G | A | Landing gear |
| B | B | Airbrake |
| C | Y | Chase / cockpit camera |
| H | | HUD on/off |
| I | | Invert pitch |
| P | Start | Pause |
| Enter | Back | Restart on the runway (after a crash or while paused) |

**Take-off:** press Shift+R for full afterburner, pull S at about 300 km/h, then press G to raise the gear.
**Landing:** lower the gear with G and touch down gently, under about 8 m/s sink rate with the nose slightly up.

## Using a real Gripen model

The grey shapes are a placeholder. To use a real model:

1. Get a Gripen model from Fab and import it (X forward, real-world scale, about 15 m long).
2. Right-click `GripenAircraft` in the C++ Classes folder → **Create Blueprint class based on GripenAircraft** → `BP_Gripen`.
3. In `BP_Gripen`, select **AircraftMesh** and pick your mesh. Move it so the wheels sit 2 m below the actor origin.
4. Make a Blueprint of `GripenGameMode` (`BP_GripenGameMode`), set **Default Pawn Class** to `BP_Gripen`, and pick it in **Project Settings → Maps & Modes → Default GameMode**.

## Code layout

```
Source/Gripen/
  Flight/GripenFlightModel.*   Flight model ported from the old game (plain C++, no engine state)
  Flight/GripenAircraft.*      The player pawn: input, cameras, Cesium start position, ground contact
  Game/GripenBases.*           Airbase table (lat/lon, runway heading and length)
  Game/GripenGameMode.*        Spawns the aircraft and HUD, reads ?base=
  UI/GripenHUD.*               Canvas HUD in Swedish
Tools/FlightTest/              Tests that run the flight model without Unreal
```

Run the flight model tests (any C++17 compiler):

```
cd Tools/FlightTest
g++ -std=c++17 -DGRIPEN_STANDALONE -I. -I../../Source/Gripen/Flight FlightTest.cpp ../../Source/Gripen/Flight/GripenFlightModel.cpp -o flighttest && ./flighttest
```

## Known limits in milestone 1

- Physics uses a flat world around the start base. Within about 100 km this works well. Long flights (for example Malmen → Kiruna) will need origin shifting later.
- Altitude is height above the WGS84 ellipsoid, which in Sweden is about 20–30 m more than height above sea level.
- You can land anywhere flat with the gear down. Runway-only landing comes with the airbase work.
