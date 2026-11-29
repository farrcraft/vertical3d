# The keyboard

Keyboard focus, tab order, keys versus typed characters, and text editing in a `TextBox`.

## The keyboard

`v3d::ui::input::Keys` routes keys to whichever component has the focus. `shell::Keyboard`
builds one and calls it, so most apps never call it directly.

### Focus

The **focus** is the one component that receives keys. `ui::Interface` holds it.

- A ui with nothing focused takes no keys. A game's movement keys keep working until
  something is clicked into or `focusFirst()` is called.
- A press moves the focus. It lands on the component pressed if that component is
  `focusable()`. Otherwise the focus is cleared. Clicking into a text box therefore means
  "type here", and clicking elsewhere stops typing.
- `escape` clears the focus.
- A component is `usable()` when it and every component holding it are enabled.
- A usable component that stops being reachable while it has the focus gives the focus up. It
  stops being reachable when it, anything holding it or its container is hidden, or when it is
  removed. A tab page that is not up counts as hidden. The next key or character goes on to the
  app's bindings. That includes `tab` and `escape`. A dialog that closes over a focused text
  box therefore does not keep taking the game's keys. `Interface::reachable(component)` answers
  whether a component is still in the tab order.
- A component that is not usable keeps the focus, whether or not it is reachable. It stops
  being usable when it or anything holding it is disabled. `tab` and `escape` still go to the
  ui. Every other key goes through to the app's bindings.
- `Interface::focused()` returns the focused component. A listener connected to
  `Interface::onFocus()` is told of every change, in the same frame.
- A focused component is drawn with a ring around its box, in the `focus` colour at
  `focus-width` thickness of its style class.

**Starting a keyboard-driven screen.** Call `Interface::focusFirst()` as the screen goes up. It
puts the focus on the first focusable component. Nothing else gives out a first focus except
a press: `tab` does nothing while nothing is focused, so a HUD nobody is looking at never
takes the keyboard. No app in this tree calls `focusFirst()`; it is covered by
`api/ui/tests` only.

### Tab order

`tab` moves the focus to the next focusable component, and `shift`+`tab` to the previous
one. The order is the draw order:

- containers in the order the document lists them
- components by `depth`, keeping listed order between equal depths
- a flow box's children in the order it holds them

The order wraps at each end. Hidden and disabled components are skipped, with everything they
hold. If the focused component was disabled, `tab` restarts at the first component. One that was
hidden or removed gives the focus up instead, as above. To change the tab order, reorder the
document. There is no tab index.

`tab` is taken whenever something is focused, even if the focus cannot move.

Every control is focusable by default. To leave one out of the tab order, set
`"focusable": false`.

### Keys and characters

The ui receives two kinds of keyboard input:

| Call | Receives | Example |
|---|---|---|
| `Keys::press(key, shifted, controlled, repeat)` | a key name from `api/input`, whether shift and control are held, and whether the key is repeating | `"backspace"`, `"arrow_left"`, `"return"`, `"tab"` |
| `Keys::text(utf8)` | characters the platform composed, as UTF-8 | `"e"`, `"É"` |

Characters arrive with shift already applied. A dead key and the key after it arrive as one
character. An input method's keys arrive as whatever characters it produced. `input::Keyboard`
also raises these characters as `event::TextInput` events for anything else that wants them.

The modifiers are passed in because a key name carries none, and `api/ui` cannot read SDL's
keyboard state.

### What each control does with a key

| Focused | Keys it takes |
|---|---|
| `Button`, `CheckBox`, `RadioButton` | `return` and `space` send its command, once however long the key is held |
| `SelectList` | `arrow_down`, `arrow_up`, `home`, `end` move the chosen row and send the command |
| `TabBar` | `arrow_right`, `arrow_left`, `home`, `end` change the page |
| `Scrollbar` | arrows along its direction move it by a line; `pageup` and `pagedown` by a page; `home` and `end` to the ends |
| `Slider` | `arrow_right`, `arrow_left` by one step; `pageup`, `pagedown` by a tenth of the range; `home`, `end` to the ends; sends its command when the value changes |
| `TextBox` | editing keys, and every key that types a character; see [Editing text](#editing-text) |

**A held `return` or `space` sends its command once.** `Keys::press` takes the key's `repeat`
flag, which `shell::Keyboard` passes from SDL. A repeat of an activation key is taken, so it
reaches no binding, and does nothing. Every other key acts on each repeat, so a held arrow keeps
moving through a list.

Rules:

- **Only a `TextBox` takes letters.** A letter reaching a focused button goes on to the
  app's bindings. A text box takes every key that will also arrive as a character, so typing
  "w" into a box does not also walk the player forward.
- A list and a tab bar do not wrap at the ends. Pressing an arrow on a list with nothing
  chosen chooses the first row.
- A scrollbar's line is the row height of its bound list, or `Scrollbar::lineStep` pixels
  for a range of its own. A scrollbar with nothing to scroll takes no keys.
- A slider with no `step` moves by a hundredth of its range per arrow.
- A key that moves nothing (an arrow at the end of a slider or scrollbar) is not taken, and
  goes on to the app.
- With control held, only a `TextBox` takes a key, and only the four editing chords. Every
  other chord goes on to the app, so `ctrl`+`s` still saves while somebody is typing.

### Game menus use commands, not focus

A game's pause menu (`Menu` and `GameMenu`) does not use focus or `Keys`. It is driven by the
`menuNext`, `menuPrevious`, `selectMenu`, `menuLess`, `menuMore` and `showGameMenu` commands
that an app's bindings send. A game can therefore bind its menu to a gamepad or any keys, and
rebind them from inside the menu. Menu items are not focusable. The two models meet only where
a menu item captures a key, which the app routes through `GameMenu::capture()`.

## Editing text

A `TextBox`, and the immediate layer's `textField()`, edit one line of UTF-8 text the same way,
through `input::LineEdit` and `input::edit()`. The line holds the text, a **caret** (where
typing goes) and an **anchor**.
Both are byte offsets, and each stands at the edge of a **grapheme cluster**. A cluster is
what a reader sees as one character, such as a letter with its accents or an emoji sequence, as
Unicode's rules divide them. The selection is the run of text between the anchor and the
caret. Nothing is selected when the two are equal.

Every operation that moves the caret either brings the anchor with it, which leaves nothing
selected, or leaves the anchor behind, which selects the run the caret crossed.

| Input | Effect |
|---|---|
| a character | replaces the selection, or is inserted at the caret |
| `backspace`, `delete` | remove the selection, or one cluster before or after the caret |
| `arrow_left`, `arrow_right`, `home`, `end` | move the caret backwards or forwards through the text, a cluster at a time; with nothing held, an arrow over a selection lands on its end |
| `shift` + any of those | move the caret and leave the anchor, extending the selection |
| `return` | a `TextBox` sends its command, and the app reads `text()`. A `textField()` gives the keyboard up |
| `control` + `a` | selects all |
| `control` + `c` | copies the selection |
| `control` + `x` | copies the selection and removes it |
| `control` + `v` | replaces the selection with the clipboard's text |
| a press | puts the caret and the anchor at the nearest edge of the cluster under the point |
| a drag | moves the caret with the cursor, selecting from where the press landed. A `TextBox` only |

- `limit` caps the text's length in bytes. A character or paste that would pass it is
  refused, but the key is still taken.
- The line slides left when the caret would pass the far edge, so a full box can still be
  typed into.
- `placeholder` is shown in the `placeholder` colour while the box is empty.
- The clipboard is a pair of callbacks, `input::Clipboard { read, write }`. `shell::Keyboard`
  supplies SDL's, to its `input::Keys` and to an immediate layer it is offered. Without a
  `write`, a cut does not remove the text. Without a `read`, a paste inserts nothing.
- A copy or a cut with nothing selected does nothing, so the clipboard keeps what it had.
- Placing the caret by clicking needs the `paint::Type` passed to `Cursor`.
- The caret, the selection and a press are found from the line laid out as a paragraph, so they
  are exact through kerned, joined and reordered text. In text read right to left the line's
  start is its right edge, and a selection that crosses text read both ways is drawn as more
  than one run. The caret goes with the character before it after typing or moving forwards,
  and with the one after it after moving backwards, which decides its side where the two are
  drawn apart.
- An input method's **composition**, the characters it is building before they are typed in,
  is shown at the caret, underlined, and shaped with the line. `shell::Keyboard` passes SDL's
  text editing events to `Keys::composing()` and to an immediate layer's `composing()`. Typing
  the characters in, or moving the caret, ends it.
