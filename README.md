# LockbarButton for VPX

LockbarButton puts the Stern Fire or Action Button lamp back in view when you zoom the lockdown bar out of the playfield. The star lens stays visible in dark burgundy while the lamp is off. When it lights up, the lens follows the ROM's color, brightness, and blink pattern.

<img src="src/ActionButtonStar.png" width="172" alt="Red LockbarButton star lens" />

[**Download LockbarButton for Windows x64**](https://github.com/ChaosSlave51/Lockbar-button-VPX/releases/latest/download/LockbarButton-Windows-x64.zip)

## Other VPX plugins

- See how far you've pulled back the analog plunger with a movable playfield meter. [Plunger Indicator for VPX](https://github.com/ChaosSlave51/plunger-indicator-VPX)
- Put a rules card or reference image on the playfield and save its placement per table. [CheatSheet for VPX](https://github.com/ChaosSlave51/CheatSheet-VPX)

## What's new in 0.3.2

- Fixed a VPMU brightness issue that could make the star look dark while the action button was lit. Verified in John Wick with the individual red, green, and blue lamp tests and All LED Test.
- Fixed the star disappearing when focus moves to another VPX window. The overlay now follows the playfield window.
- The supported Stern SAM titles are AC/DC, Star Trek, and The Walking Dead. See the [supported editions](#stern-sam-via-pinmame).

## Install

You need Windows x64 and Visual Pinball X 10.9 in borderless fullscreen or windowed mode. Stern SAM games use VPX's bundled PinMAME plugin. SPIKE 2 games use [VPMU](https://github.com/VPMUnleashed/vpmu).

1. Close VPX and extract the ZIP.
2. Press **Win+R**, enter `%APPDATA%\VPinballX\10.9\plugins`, and press Enter. If you use a custom VPX preferences directory, open its `plugins` folder.
3. Copy the entire `LockbarButton` folder into `plugins`. Keep `plugin.cfg` and `plugin-lockbarbutton64.dll` together.
4. While a table is running, press **F12**, open **Plugins → LockbarButton**, and enable it. To enable it through the INI, close VPX and add or update this section in the active `VPinballX.ini`.

   ```ini
   [Plugin.LockbarButton]
   Enable = 1
   ```

5. Launch a supported table. The star starts near the right edge, about three-quarters of the way down the playfield screen.

**If the star is missing at startup**, give the ROM time to reach attract mode. The star appears once LockbarButton can read the lamp outputs. If your game accepts coins, the coin input responding is a good sign the ROM is ready.

## Move or resize

1. Open **F12 → Plugins → LockbarButton**.
2. Adjust **Horizontal position**, **Vertical position**, and **Diameter**. **Preview position** keeps the star lit while you adjust it.
3. Turn **Preview position** off to resume live lamp colors.
4. Select **Save changes → Save Globally** to keep the position and size across tables and VPX restarts. **Save as Table Override** applies the changes to the current table only.

The default diameter is 12% of the shorter edge of the playfield window. You can adjust it from 1% to 30%.

## Upgrade from Action Button HUD

With VPX closed, move the old `actionbuttonhud` folder out of `plugins`. In `VPinballX.ini`, rename `[Plugin.ActionButtonHUD]` to `[Plugin.LockbarButton]` to carry over your settings. If that section already exists, copy your preferred values into it. Then install the `LockbarButton` folder from the new ZIP.

## Table support

LockbarButton detects the ROM set in use. Table mods that run the same set use the same lamp mapping.

### Stern SAM via PinMAME

| Game | ROM edition | PinMAME lamp IDs |
| --- | --- | --- |
| AC/DC | Pro | 63, single lamp |
| AC/DC | Premium / LE, including Luci | 59, 60, 61 (R, G, B) |
| Star Trek (Stern, 2013) | Pro | 3, single lamp |
| Star Trek (Stern, 2013) | Premium / LE | 78, 77, 76 (R, G, B) |
| The Walking Dead | Premium / LE | 122, 121, 120 (R, G, B) |

The Walking Dead Pro lacks a Fire button. A VPX table labeled Star Trek LE can still use a Pro ROM. Sets such as `st_162` use the single Fire lamp, and sets such as `st_161h` use the RGB lamp.

The lamp addresses follow the [AC/DC Pro manual](https://www.sternpinball.com/wp-content/uploads/2019/06/ACDC_Pro_web.pdf#page=18), [AC/DC Luci manual](https://www.sternpinball.com/wp-content/uploads/2019/06/ACDC_Luci_web.pdf#page=18), and the PinMAME machine references for [Star Trek Pro](https://games.visualpinball.org/machines/stern-star-trek-pro-2013/), [Star Trek Premium / LE](https://games.visualpinball.org/machines/stern-star-trek-premium-limited-edition-2013/), and [The Walking Dead](https://games.visualpinball.org/machines/stern-the-walking-dead-premium-limited-edition-2014/).

### Stern SPIKE 2 via VPMU

These families have mappings for compatible VPMU ROM sets.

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

The Jurassic Park and Star Wars Home Editions lack this button. ROM detection and lamp mapping were checked with Venom Pro and Godzilla on VPX 10.9 BGFX.

## Build from source

From an x64 Visual Studio Developer Command Prompt with the Windows SDK available, run:

```bat
src\build.cmd
```

The build produces `src/build/plugin-lockbarbutton64.dll` with the lens artwork embedded. To install a local build, place the DLL and `src/plugin.cfg` together in the `LockbarButton` plugin folder.

The source is licensed under [GPL-3.0-or-later](LICENSE). The bundled VPX plugin SDK attribution is in [src/sdk/VPX-SDK-LICENSE.txt](src/sdk/VPX-SDK-LICENSE.txt).
