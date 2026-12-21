# Playdate SDK, Flutter and pdui names

Playdate SDK 3.1.2 features that started out as gaps in pdui, what Flutter calls
the same thing, and the pdui API that now covers them. Core Flutter names were checked against Flutter 3.44.8.
*(package)* means not part of Flutter, so a pub.dev package is the usual answer.

## High value

| Playdate SDK | Flutter name | Match | pdui |
|---|---|---|---|
| `drawTextInRect` alignment | `Text(textAlign: TextAlign.center)` | exact | `pdui_paragraph_styled`, `pdui_text_styled` |
| `kWrapCharacter` (break long words) | `Text(softWrap: true)`, the default | close | `pdui_paragraph` |
| `LCDBitmapTable`, `getTableBitmap` | `Image` with an animated GIF; `CircularProgressIndicator` for spinners | partial | `pdui_animated_image`, `pdui_spinner` |
| CoreLibs `blinker` | `AnimatedOpacity` / `FadeTransition` | partial | `pdui_blink_on` |
| CoreLibs `crankIndicator`, `isCrankDocked` | none; nearest is `MaterialBanner` | none | `pdui_crank_indicator` |
| CoreLibs `getCrankTicks` | `ListWheelScrollView` + `FixedExtentScrollPhysics` | partial | `pdui_crank_ticks` |
| `LCDBitmapFlip` | `Transform.flip(flipX:, flipY:)` | exact | `pdui_image_flipped` |
| `getReduceFlashing` | `MediaQuery.disableAnimationsOf(context)` | close | `pdui_reduce_flashing`, `pdui_blink_on` |

## Medium value

| Playdate SDK | Flutter name | Match | pdui |
|---|---|---|---|
| `setTextTracking` | `TextStyle(letterSpacing:)` | exact | `PduiTextStyle.tracking` |
| `setTextLeading` | `TextStyle(height:)` | close: multiplier, not pixels | `PduiTextStyle.leading` |
| `setDrawMode` | `ColorFiltered`, or `TextStyle(color:)` for text | close | `pdui_draw_mode` |
| `tileBitmap` | `DecorationImage(repeat: ImageRepeat.repeat)` | exact | `pdui_tiled_image` |
| `setStencilImage` | `ShaderMask`, or `ClipPath` for shapes | close | `pdui_stencil` |
| CoreLibs `gridview` section headers | `SliverMainAxisGroup` + `PinnedHeaderSliver` | close | `pdui_section_view` |
| CoreLibs `gridview` horizontal scroll | `GridView(scrollDirection: Axis.horizontal)` | exact | `PduiGridViewStyle.axis` |
| CoreLibs `easing` | `Curves` | exact | `pdui_ease_*` |
| CoreLibs `qrcode` | `qr_flutter` *(package)* | package | `pdui_qr_encode`, `pdui_qr_code` |

## Low value

| Playdate SDK | Flutter name | Match | pdui |
|---|---|---|---|
| `playdate_video`, `videostream` | `VideoPlayer` from `video_player` *(package)* | package | `pdui_video`, `pdui_video_stream` |
| `playdate_tilemap` | `flame_tiled` *(package)* | package | `pdui_tilemap` |
| `addMenuItem` and friends | `PlatformMenuBar`, `MenuAnchor` | partial | `pdui_menu_bind_checkmark`, `pdui_menu_bind_options` |
| `setMenuImage` | none | none | `pdui_set_menu_image` |
| `getLocalizedText` | `Localizations` | close | `pdui_tr` |
| `shouldDisplay24HourTime` | `MediaQuery.alwaysUse24HourFormatOf(context)` | exact | `pdui_clock` |
| `getBatteryPercentage`, `getPowerStatus` | `battery_plus` *(package)* | package | `pdui_battery` |
| `network->http` | `http`, with `FutureBuilder` *(package)* | package | `pdui_fetch`, `pdui_async_builder` |
| `requestAccess`, `requestMicAccess` | `permission_handler` *(package)* | package | `pdui_request_network`, `pdui_request_microphone` |
| `network->getStatus` | `connectivity_plus` *(package)* | package | `pdui_wifi` |
| `scoreboards` | `games_services` *(package)*; `DataTable` for the UI | package | `pdui_leaderboard` |
