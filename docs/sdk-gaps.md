# Playdate SDK, Flutter and pui names

Playdate SDK 3.1.2 features that started out as gaps in pui, what Flutter calls
the same thing, and the pui API that now covers them. Core Flutter names were checked against Flutter 3.44.8.
*(package)* means it is not in Flutter itself, so a pub.dev package is the usual answer.

## High value

| Playdate SDK | Flutter name | Match | pui |
|---|---|---|---|
| `drawTextInRect` alignment | `Text(textAlign: TextAlign.center)` | exact | `pui_paragraph_styled`, `pui_text_styled` |
| `kWrapCharacter` (break long words) | `Text(softWrap: true)`, the default | close | `pui_paragraph` |
| `LCDBitmapTable`, `getTableBitmap` | `Image` with an animated GIF; `CircularProgressIndicator` for spinners | partial | `pui_animated_image`, `pui_spinner` |
| CoreLibs `blinker` | `AnimatedOpacity` / `FadeTransition` | partial | `pui_blink_on` |
| CoreLibs `crankIndicator`, `isCrankDocked` | none; nearest is `MaterialBanner` | none | `pui_crank_indicator` |
| CoreLibs `getCrankTicks` | `ListWheelScrollView` + `FixedExtentScrollPhysics` | partial | `pui_crank_ticks` |
| `LCDBitmapFlip` | `Transform.flip(flipX:, flipY:)` | exact | `pui_image_flipped` |
| `getReduceFlashing` | `MediaQuery.disableAnimationsOf(context)` | close | `pui_reduce_flashing`, `pui_blink_on` |

## Medium value

| Playdate SDK | Flutter name | Match | pui |
|---|---|---|---|
| `setTextTracking` | `TextStyle(letterSpacing:)` | exact | `PuiTextStyle.tracking` |
| `setTextLeading` | `TextStyle(height:)` | close: multiplier, not pixels | `PuiTextStyle.leading` |
| `setDrawMode` | `ColorFiltered`, or `TextStyle(color:)` for text | close | `pui_draw_mode` |
| `tileBitmap` | `DecorationImage(repeat: ImageRepeat.repeat)` | exact | `pui_tiled_image` |
| `setStencilImage` | `ShaderMask`, or `ClipPath` for shapes | close | `pui_stencil` |
| CoreLibs `gridview` section headers | `SliverMainAxisGroup` + `SliverGrid` + `PinnedHeaderSliver` | close | `pui_section_view` |
| CoreLibs `gridview` horizontal scroll | `GridView(scrollDirection: Axis.horizontal)` | exact | `PuiGridViewStyle.axis` |
| CoreLibs `easing` | `Curves` | exact | `pui_ease_*` |
| CoreLibs `qrcode` | `qr_flutter` *(package)* | package | `pui_qr_encode`, `pui_qr_code` |

## Low value

| Playdate SDK | Flutter name | Match | pui |
|---|---|---|---|
| `playdate_video`, `videostream` | `VideoPlayer` from `video_player` *(package)* | package | `pui_video`, `pui_video_stream` |
| `playdate_tilemap` | `flame_tiled` *(package)* | package | `pui_tilemap` |
| `addMenuItem` and friends | `PlatformMenuBar`, `MenuAnchor` | partial | `pui_menu_bind_checkmark`, `pui_menu_bind_options` |
| `setMenuImage` | none | none | `pui_set_menu_image` |
| `getLocalizedText` | `Localizations` | close | `pui_tr` |
| `shouldDisplay24HourTime` | `MediaQuery.alwaysUse24HourFormatOf(context)` | exact | `pui_clock` |
| `getBatteryPercentage`, `getPowerStatus` | `battery_plus` *(package)* | package | `pui_battery` |
| `network->getStatus` | `connectivity_plus` *(package)* | package | `pui_wifi` |
| `scoreboards` | `games_services` *(package)*; `DataTable` for the UI | package | `pui_leaderboard` |
