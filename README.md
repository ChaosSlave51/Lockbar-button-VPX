# LockbarButton for VPX

LockbarButton puts the Stern SPIKE 2 Action Button lamp back in view when you zoom the lockdown bar out of the playfield. The star lens stays visible in dark burgundy while the lamp is off. When it lights up, the lens follows the ROM's color, brightness, and blink pattern.

<img src="src/ActionButtonStar.png" width="172" alt="Red LockbarButton star lens" />

[**Download LockbarButton for Windows x64**](https://github.com/ChaosSlave51/Lockbar-button-VPX/releases/latest/download/LockbarButton-Windows-x64.zip)

## Install

You need Windows x64, Visual Pinball X 10.9, and [VPMU](https://github.com/VPMUnleashed/vpmu) configured for the table you want to play. Use borderless fullscreen or windowed mode.

1. Close VPX and extract the ZIP.
2. Press **Win+R**, enter `%APPDATA%\VPinballX\10.9\plugins`, and press Enter. If you use a custom VPX preferences directory, open its `plugins` folder.
3. Copy the entire `LockbarButton` folder into `plugins`. Keep `plugin.cfg` and `plugin-lockbarbutton64.dll` together.
4. In VPX, open **Settings → Plugins → LockbarButton** and enable it. You can reach Settings with **F12** while a table is running. To enable it through the INI, close VPX and add or update this section in the active `VPinballX.ini`.

   ```ini
   [Plugin.LockbarButton]
   Enable = 1
   ```

5. Launch a supported SPIKE 2 table through VPMU. The star starts near the right edge, about three-quarters of the way down the playfield screen.

**If the star is missing at startup**, give the ROM time to reach attract mode. The star appears once LockbarButton can read the lamp outputs from VPMU. If your game accepts coins, the coin input responding is a good sign the ROM is ready.

## Move or resize

Open **F12 → Settings → Plugins → LockbarButton**. Turn on **Preview position** to hold the star lit while you adjust **Horizontal position**, **Vertical position**, and **Diameter**. Turn preview off to resume live lamp colors. The default diameter is 12% of the shorter edge of the playfield window, and you can adjust it from 1% to 30%. One set of settings applies across supported tables.

## Upgrade from Action Button HUD

With VPX closed, move the old `actionbuttonhud` folder out of `plugins`. In `VPinballX.ini`, rename `[Plugin.ActionButtonHUD]` to `[Plugin.LockbarButton]` to carry over your settings. If that section already exists, copy your preferred values into it. Then install the `LockbarButton` folder from the new ZIP.

## Table support

LockbarButton detects the running VPMU ROM and reads the cabinet lamp outputs. It includes mappings for these SPIKE 2 families when a compatible VPMU ROM set is running.

| | | |
| --- | --- | --- |
| Batman ’66 | Aerosmith | Star Wars |
| Guardians of the Galaxy | Deadpool | The Munsters |
| Black Knight: Sword of Rage | Jurassic Park | Elvira’s House of Horrors |
| Stranger Things | Teenage Mutant Ninja Turtles | Avengers: Infinity Quest |
| Led Zeppelin | The Mandalorian | Godzilla |
| Rush | James Bond 007 | James Bond 007 60th Anniversary |
| Foo Fighters | Venom | JAWS |
| John Wick | The Uncanny X-Men | Metallica Remastered |
| Dungeons & Dragons | King Kong: Myth of Terror Island | |

The Jurassic Park and Star Wars Home Editions lack this button. ROM detection and lamp mapping were checked with Venom Pro and Godzilla. The current release was tested with Venom Pro on VPX 10.9 BGFX.

## Build from source

From an x64 Visual Studio Developer Command Prompt with the Windows SDK available, run:

```bat
src\build.cmd
```

The build produces `src/build/plugin-lockbarbutton64.dll` with the lens artwork embedded. To install a local build, place the DLL and `src/plugin.cfg` together in the `LockbarButton` plugin folder.

The source is licensed under [GPL-3.0-or-later](LICENSE). The bundled VPX plugin SDK attribution is in [src/sdk/VPX-SDK-LICENSE.txt](src/sdk/VPX-SDK-LICENSE.txt).
