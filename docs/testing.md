# Test your widgets

`src/pdui_test/` does for pdui what `flutter_test` does for Flutter. Tests build
your widgets, press buttons and check the screen on your computer, without the
Simulator or a Playdate.

```c
#include "pdui_test.h"

#include "game.h" // your page: build_page and Game

PDUI_TEST(ok_closes_the_dialog) {
    Game game = { .dialog_open = 1 };
    pdui_pump(build_page, &game);
    pdui_expect(pdui_find_text("Save changes?"), PDUI_FINDS_ONE);

    pdui_press(kButtonA);
    pdui_pump(build_page, &game);
    pdui_expect(pdui_find_text("Save changes?"), PDUI_FINDS_NOTHING);
}

int main(int argc, char** argv) {
    return pdui_run_tests((argc > 1) ? argv[1] : NULL);
}
```

`build_page` is the function that builds your tree:
`PduiWidget* build_page(PduiArena* arena, void* userdata)`.

## Run the tests

Copy `src/pdui_test/` next to `src/pdui/`. Compile both with your page and the
tests, but leave `src/pdui_test/` out of the game:

```sh
cc -std=gnu11 -g -fsanitize=address,undefined \
  -DTARGET_EXTENSION=1 -DTARGET_SIMULATOR=1 \
  -Isrc -Isrc/pdui -Isrc/pdui_test -I"$PLAYDATE_SDK_PATH/C_API" \
  src/pdui/*.c src/pdui_test/*.c src/game.c tests/*.c -lm -o run_tests
./run_tests         # all tests
./run_tests dialog  # the tests with "dialog" in their name
```

A failed check prints the line and the texts that were in the tree:

```
  tests/test_game.c:12: expected 0 of text "Save changes?", found 1
    the texts in the last frame:
    "Save changes?"
    "OK"
FAILED ok_closes_the_dialog
1 of 1 tests failed
```

## From flutter_test

| flutter_test | pdui_test |
| --- | --- |
| `testWidgets` | `PDUI_TEST(name) { ... }` |
| `pumpWidget`, `pump` | `pdui_pump(build_page, &state)`: one frame |
| `pump(duration)` | `pdui_pump_for(build_page, &state, seconds)` |
| `find.text`, `find.textContaining` | `pdui_find_text`, `pdui_find_text_containing` |
| `find.byType` | `pdui_find_kind(PDUI_WIDGET_SLIDER)` |
| `expect(finder, findsOneWidget)` | `pdui_expect(finder, PDUI_FINDS_ONE)` |
| `findsNothing`, `findsWidgets`, `findsNWidgets(3)` | `PDUI_FINDS_NOTHING`, `PDUI_FINDS_SOME`, `3` |
| `expect(value, matcher)` | `PDUI_CHECK(condition)` |
| `tester.tap` | `pdui_tap(finder)`, or `pdui_press(kButtonA)` on the focused button |
| `tester.sendKeyEvent` | `pdui_press(kButtonDown)`, `pdui_turn_crank(90.0f)` |
| `tester.getRect` | `finder.rect` |
| a mocked HTTP client | `pdui_fake_response(200, "...")` |
| a mocked permission | `pdui_fake_permission(kAccessAsk)`, `pdui_fake_answer(true)` |

## Focus

The kit gives focus to the first button, and the d-pad moves the focus as in
`pdui_focus_move`. When your own code decides which button is focused, that
button gets the presses. Your code reads the d-pad with `getButtonState`, which
sees `pdui_press` in the next frame.

## The fake Playdate

`pdui_fake` stands in for the device, and starts from scratch in every test. Pass
`&pdui_fake.api` to code that needs a `PlaydateAPI*`. Set the fields to change
what the device reports, such as `pdui_fake.battery = 5.0f`.

pdui's own SDK calls have a fake. When your game calls another function, the
tests stop and the call stack shows which one. Add a fake for the function:

```c
static PDLanguage japanese(void) {
    return kPDLanguageJapanese;
}

PDUI_TEST(the_title_is_translated) {
    pdui_fake.system.getLanguage = japanese;
    ...
}
```

## Limits

- Every character is 8 x 10 px. Test positions relative to each other, and check
  the real font on a Playdate.
- The tests do not compare pictures, because drawing goes nowhere.
- Time moves 20 ms per frame. The date is always 1 January 2000.
- The files need clang or gcc.
