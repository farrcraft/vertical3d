# How input is routed

This document is for someone changing `api/ui` itself. It covers how the cursor, the keys and
focus reach a component, and the shell's keyboard. [README.md](README.md) covers the classes
and the frame, and this document assumes it.

## Cursor

`input::Cursor` holds the `Interface`, the dispatcher, an optional `paint::Type`, and two weak
pointers: the component a press is held on, and the component hovered. They are weak so that
a container unloaded mid-press is not kept alive.

`press(point)`:

1. Offers the point to an open menu bar first, in whichever container holds it, and then to
   each visible container in document order, stopping at the first that takes it. Within a
   container:
   - each menu bar's `press()`, then each toolbar's `press()`
   - then `Container::pick()`

   A strip is offered the point only when `accepts()` takes it and it is pickable. The menu
   bars and the toolbars are each offered it in the reverse of the order they are drawn, so
   the strip drawn on top takes it. A strip sends nothing. Its `press()` returns a
   `component::Taken`: whether it took the press, and the button or item it chose.
   `chosen()` sends that item's command through `dispatch()`.
2. Moves the focus once, through `Interface::focus()`: to the picked component, or to nothing
   when a strip took the press or nothing did. `focus()` ignores a component that is not
   focusable. The new focus is worked out before the focus moves, so a press from one text box
   to another never passes through nothing, and text input stays on.
3. On a picked component: holds it and calls `act()`.

`act()` is a switch on the component type:

- `SelectList`: selects the row under the point, then dispatches.
- `TabBar`: selects the tab under the point; sends nothing.
- `Scrollbar`: jumps the thumb to the point; sends nothing.
- `Slider`: jumps the thumb to the point; dispatches if the value changed.
- `TextBox`: places the caret and anchor at the point through `TextBox::place()`, and sends
  nothing. The box hit tests its line laid out in the type.
- every other type: dispatches.

`dispatch()` asks `input::command()` for the event and sends it through `input::send()`.

`input::command()` is the one rule for what any component sends. It covers a tree component the
cursor or a key activated, a toolbar's button, and a menu's item, from a menu bar or a game
menu. A component that is not `usable()` sends nothing. A menu item sends its event
carrying the value it holds. `menu::Menu::dispatch()` sends through it too.

`motion(point)`: if a press is held, calls `follow()` and returns true. `follow()` is a switch
naming the components a press drags: a scrollbar, a slider (dispatching when the value
changes), and a text box (extending the selection). Otherwise every strip is told about the
motion so that a button the cursor left stops showing hover, and then the tree is picked.
`hover()` lights the newly hovered button and restores the old one. A disabled button's state
is never changed.

`release(point)` calls `follow()` one last time and drops the held component. It sends
nothing.

## Keys

`input::Keys::press(key, shifted, controlled)`:

1. Hands the key to an open menu bar, when a shown container holds one that `accepts()` takes.
   `opened()` finds it. The bar's `key()` returns a `component::Taken`, and the chosen
   item's command is sent through `input::command()`. A bar hidden or disabled while open is
   passed over, so a return never sends an item no one can see.
2. Returns false when nothing is focused.
3. Clears the focus and returns false when the focused component is `usable()` but not
   `Interface::reachable()`: it was hidden or removed while it held the focus, so the key goes on
   to the app.
4. `tab` calls `Interface::focusNext(!shifted)` and returns true.
5. `escape` clears the focus and returns true.
6. Returns false when the focused component is not `usable()`. Tab and escape are handled
   first, so the focus can always leave a disabled component.
7. Calls `act()`, a switch on the focused component's type:
   - `TextBox` goes to `edit()`.
   - `SelectList` to `choose()`, `TabBar` to `turn()`, `Scrollbar` to `nudge()`, `Slider`
     to `slide()`.
   - Every other type falls out of the switch. Then a control chord returns false, a key
     other than `return` or `space` returns false, and `return` or `space` sends
     `input::command()` and returns true.

`choose()` and `turn()` share `step()`, which moves an index without wrapping. Only `edit()`
takes a key that composes text. It recognises such a key by its name being one character
long, because `api/input` names a key one character wide when it types a character and with
a word when it does not.

`Keys::text(utf8)` goes first to an open menu bar capturing into a text or a numeric input
item, whose `type()` appends it to the item's value. Otherwise it inserts into the focused
component only when `traits(type).text` is set and
the component is usable. A usable component that is not reachable gives up the focus, as in
`press()`. It returns true even when the insert was refused.

A `TextBox` sends its command from `edit()` on `return`, reading `box->event()` directly.
`input::command()` returns no event for a `TextBox`, so a click into a box never submits it.
Every other key reaching a `TextBox` goes to `input::edit()` on the box's `LineEdit`, which is
the same function `Immediate::press()` calls. The editing rules therefore have one
implementation for both ui models.

## Menu bars

`menu::Bar` chooses and never sends. `choosable()` is the one test of an item the cursor or a
key can land on: it is there, it is not a separator, and `accepts()` takes it. `itemAt()` and
`step()` both ask it, so the arrows skip what the cursor skips.

`choose()` decides what choosing an item does once its submenu, if it has one, is handled. An
item whose type `menu::captures()` names starts a capture, through `Menu::listen()` on the
menu the bar opened. The bar stays open, and `capturing()` returns the item. Any other item
closes the bar and is returned as chosen. While a capture is under way, `key()` passes every
key to `finish()`. There escape cancels, and return or space returns the item as chosen. A key
input takes the key's name as its value and is returned at once. `open()` cancels a capture on the
menu it replaces, so closing the bar or opening another menu ends it, and a press ends it first.

`MenuRenderer::trailer()` writes the capture mark where the captured item's shortcut goes,
and an input item's value once it has one.

## Focus

`Interface::focus(component)` writes `Component::focused()` on the old and new components, then
publishes the move to the listeners on `onFocus()` if the focus changed. The flag lives on the
component so that painting a component reads only the component. The engine holds the focused
component as a weak pointer.

`Interface::tabOrder()` builds the list that `focusFirst()` and `focusNext()` move through, by
walking every visible container with `forEachDrawn()` and collecting the focusable components
`accepts()` takes. `forEachDrawn()` visits no held item, so a strip's buttons and a menu's items
are not in it.

## Shell keyboard

`shell::Keyboard` turns `SDL_EVENT_KEY_DOWN` into `Keys::press()` with the name from
`input::keyName()` and the modifiers from the event, and `SDL_EVENT_TEXT_INPUT` into
`Keys::text()`. It connects `follow()` to `Interface::onFocus()`. `follow()` turns
`Window::textInput()` on exactly while the focused component's traits say it takes text, a menu
bar's capture does as `Keys::typing()` says, or the immediate layer has a field with the
keyboard. A capture moves no focus, so `follow()` also runs after each key down. It listens to
the layer through `Immediate::onTyping()`. Both connections are scoped, so the adapter releases
its own two as it goes and leaves every other listener connected. A second text-taking component
type needs only its `traits().text` flag set.

The retained ui is offered each key first, through `Keys`, and the immediate layer gets only
what `Keys` returned false for. With no `ui::Interface`, `Keys` takes nothing, so every key goes to
the layer.
