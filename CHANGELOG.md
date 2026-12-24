# Changelog

## 0.2.0 (unreleased)

- New `Config::seeThroughPages`: pages and the rail leave their background to the window behind
  them, for one picture under the whole window. New `Config::railWidth`. `Rail::setCurrent(-1)`
  marks no place, for a page that is not one of them (search results). In a window too short for
  everything the rail drops the app's mark before a place is cut.
- The list of pages in Settings is as wide as its longest name needs, also in large text.
- New `Config::adjustTokens`: an app may change the finished colours each time they are worked out,
  so a whole window can take the colours of what it shows. Set again with `setConfig`.
- New LineSlider: a value set along a thin line, by a press, a drag, the keys or the wheel. With
  setPaint() the line is a wider track painted with a gradient, so it shows what each place on it
  gives, and the knob is a white ring around a colour. New paintChecks(): the checks behind
  see-through colours.
- New setLeadingWidget(): a widget of the app's own at the start of a field, inside its box, such as a
  sample of the colour typed in it.
- New icons: arrow-up-down, blend, clock, contrast, droplet, eraser, file-code, image-down, pipette
  and shuffle.
- The rail's app tile is named `railBrand` and draws with `tokens(widget)`, so an app can give it
  an accent of its own with `setScopedBrand`.
- A sheet closed from the keyboard gives the part that opened it its focus ring back only if
  that part showed one when the sheet opened: a button clicked, then Esc, shows no ring.
- A part of a window can have an accent of its own: `setScopedBrand(scope, brand)` makes the
  widgets in `scope` draw their accent, links, main buttons, switches, toned icons and busy
  rings from `brand`, worked out for the theme and mood as the app's brand is, while the rest of
  the window keeps the app's. `tokens(widget)` and `color(tone, widget)` give what a part that
  paints itself should use. Set again with nearby colours, frame by frame, it fades.
- Fields, text areas, number boxes and drop-downs show their focus edge only when the keyboard
  brought the focus there, as the focus ring does; a click no longer leaves them outlined. In a
  clicked field the caret says where the typing goes.
- Esc closes only what is on top: an open sheet, or the text in a search field, takes the key
  before a window-wide Esc shortcut (such as a page's Back) behind it.
- No focus ring or edge appears after a click when the part that had the focus is hidden (a
  narrower window folding it away) and the focus moves on by itself: a ring now needs the
  keyboard to have been used last, as well as a keyboard reason. The key must be one that moves the
  focus (Tab or an arrow): Esc leaving a page, Enter or a letter that hides the focused part no
  longer leaves a ring where the focus lands.
- New ListRow::setTitleMark(): a small mark, such as the Pro mark, right after a row's name. It
  follows the name however long it is, and the name is cut before the mark is pushed out.
- A sheet's body scrolled away from its top passes under a hairline below the title, instead of
  running up against the title's words. At the top the line goes, so a sheet that does not scroll
  looks as before.
- Switching the theme or the text size is about three times quicker in a full window: the old
  style sheet is cleared before the new one is set.
- In a right-to-left window a menu's key reads "Ctrl+," instead of ",+Ctrl", and a cut label keeps
  an Arabic or Hebrew name in its own direction, with its numbers in place and its "..." at its own
  end. New leftToRightRun() and ownDirectionRun() for apps that draw such text themselves.
- Words from outside an app are shown as written: label(), ElidedLabel, list notes, toasts and menu
  headings no longer guess rich text, so a station or song name with tags in it is neither drawn
  bold nor turned into a link or a picture. Markup the app wrote itself still goes through
  Paragraph, NoteBox or setTextFormat(Qt::RichText). New plainTip() for tooltips, which guess rich
  text too; tipWithKey, tipWithKeys and the module's own tooltips use it.
- ui_lint fails on a QLabel made in place whose text format is never set, and on a tooltip given
  anything but fixed words without plainTip().
- More apps and Keyboard shortcuts no longer take the keyboard as they are made, before they open; a
  sheet takes it when it opens and gives it back on closing to the control that had it.
- A toast whose Undo or Close is used from the keyboard (reached with F6) gives the keyboard back, with
  its ring, to where it was before (or, when that part is gone, to the part that had it when the
  toast came), instead of leaving it nowhere.
- A sheet closed from the keyboard gives it back with the focus ring showing, so the user sees where it
  went; closed with the pointer, no ring is drawn. Opened from the keyboard, its first control shows
  the ring the same way.
- Tab lands on a segment box's chosen segment, not its first: before, the theme's "Same as the
  desktop" took the keyboard while "Dark" was chosen, and Space changed the theme.
- The Settings sheet's scrolling pane, a Tab stop, is named after the page it shows.
- New focusReasonNow(): the reason to give a part the keyboard on the user's behalf, so it shows
  the ring when the keyboard was in use.
- The Settings sheet's page list scrolls, and follows the keyboard, when it is taller than the
  room (large text, a short window); the panes no longer squeeze its names, and in a short
  window they give way down to a few rows.
- A field deleted with the keyboard in it no longer crashes: the field's tidying on focus out
  waits until the field is whole or gone.
- The rail's status can be taken away (Rail::clearStatus), for a job that was turned off.
- A window can hold its toasts back (holdToasts), for a film in full screen: one already showing waits
  too, and let go, the last three come one after another.
- Hairlines show on what floats in dark: sheets, menus, drop-down lists, tooltips and toasts draw
  their lines and edges in the new `borderRaised`, since `border` all but vanished on them (1.03 to 1).
  `hairlineColor(widget)` gives the right one for a line an app draws itself.
- Busy rings, busy buttons and bars with no amount turn while the desktop has animations off: they
  say that work goes on, and standing still they look like a hang. Slides, fades and the shine on a
  bar with an amount still stop.
- The title of a page that was not in view when the text size changed has its whole height.
- A switch can stand at the middle of its lines (Switch::setMiddle), for lists of settings.
- A shortcut of two presses, one after the other, is told as "G then C".
- A toast can stand above a bar at the foot of a window, instead of over it (keepToastsAbove).
- Text fields and drop-down lists keep their round corners at every text size; at some sizes, such as
  110%, they were drawn square.
- The wheel never changes a drop-down list that is closed, wherever it stands, and a number field only
  after a click into it. On a page that scrolls it moves the page past every field.
- The letters of a page title are no longer cut at their tails, and stand as close as drawn.
- Settings keeps its controls at one right edge on every page, with and without a scroll bar, and takes
  a note above its sections.
- An app can make any words strong (setStrong), and keep a page's right margin when its scroll bar
  comes and goes (keepRightMargin).
- The dot at the rail's foot turns amber when what its line says is not well, such as Offline.
- The icon of a note with a button stays on its first line with larger text, in a sheet too.
- A button can change its icon, and colour the icon alone, for one that shows a state such as Saved.
- The overlap guard knows an app's own floating list by its "floating" property.
- A bookmark icon, in outline and filled, for things a user saves.
- A list of any length: LongList keeps only the rows in sight, so five thousand open and scroll like fifty.
- A long list scrolls with its rows whole; rows with two lines were squeezed together, and their
  tiles cut off.
- A menu can open right above its button, for a button at the foot of a window, such as a player's
  controls.
- A sheet whose content can grow, such as a web page, can be resized: drag an edge or the corner, or fill
  the window with a button beside Close.
- The rail tells an app about a click on the place it is already at, so a page opened from Home can go
  back there with Home.
- Enter presses the button that has the focus on a sheet, instead of the main one.
- The icon of a status line stays on the middle of its first line where the desktop's font has low
  lines, as on Windows.
- A sheet grows to what its content needs, so nothing at its right side is cut off in a wide font,
  and comes closer to the sides of a narrow window when its buttons need the room.
- In a narrow window the list at the side of Settings takes only what its names need.
- An app can give the fill of its main buttons itself, for a colour the mood would change, such as
  a red that turns coral in Stage.
- A choice in a drop-down list can carry the Pro mark.
- About, the rail, the mark beside a toolbar and an icon tile can show the app's own icon as it is,
  for an app whose icon is a full picture.
- The keyboard shortcuts sheet is as tall as its list: no empty stretch under it, and no scroll
  bar with nothing to scroll.
- On a chosen segment the Pro mark is drawn like the label beside it; in dark it nearly vanished on the lifted piece.
- In dark, the chosen segment stands clear of its track on every surface, in a sheet too; it was close to the track and to a segment under the pointer.
- A note can show work under way, such as a download, as a progress line in place of its
  words, with its button beside it.
- A list row whose words change often, such as a download's progress, keeps its place: the
  rows under it no longer jump.
- A note that loses its Dismiss button sits as it did before it had one.
- A person icon, for an Account entry in a menu.
- A note can carry a Dismiss button, for a line shown once, such as news at the top of a page.
- A tooltip's words take the app's theme, so they stay readable when the app is light and the
  desktop dark, or the other way round.
- A link inside text is underlined, so it stands out from small or grey words around it.
- A number box is the same height as a text field beside it, so forms line up and need less
  room.
- A sheet can bring a message that just appeared under its fields into view, so a warning shown
  after pressing its button is seen even when the sheet scrolls.
- Links inside text take the new colour when the theme changes, so they stay easy to read
  after switching from dark to light or back.
- On Wayland, a drop-down list with no room under its field opens right above it, and a menu
  near the bottom of the screen right above its point, instead of a shadow's height away.
- A More apps sheet: every app from Ktechpit with its own icon, its line, and Get or
  Installed, with a search and Refresh. Only the list scrolls, never the sheet around it.
- About shows the other apps with their own icons and can link to the whole list with See all
  apps.
- A list row can show a picture of its own in place of an icon tile, such as an app's icon.
- A menu with a Pro mark is wide enough for it: the mark no longer touches the menu's edge.
- A separator in a drop-down list is a thin line, as in menus, instead of an empty row.
- The box shown when files cannot be dropped is a soft step again, not a dark block.
- Links inside note boxes are deep enough to read on every note colour, for every app colour.
- On Wayland a drop-down's list opens right under its field again, instead of a little to the
  right and below it.
- The list of pages in Settings stands apart from the sheet in the light theme too, on the
  page's grey, instead of blending into the white sheet.
- A question that stands in for a sheet and is closed in any way gives the sheet back, with
  the focus on the control that asked. A menu opened at the edge of a screen stays on that
  screen.
- A progress line puts its count under the words when both do not fit on one line, instead of
  squeezing the words into a narrow column.
- Files held over a window wash the whole of it, with the page faintly under the box, instead
  of a box that left the window's edge bare.
- A number box looks like a text field, with small up and down arrows at its end.
- A choice too long for its box ends in "..." with the whole of it in the tooltip, instead of
  running under the arrow.
- A toolbar keeps hidden what the app hid: folding and unfolding for the window's width no
  longer shows it again, it does not count toward the bar's narrowest width, and a More
  button never opens an empty menu.
- A split button: the usual action at a click, and beside it an arrow with a menu of other
  ways to do the same thing, such as "Copy text with times".
- A list of details: names and their values, one pair to a line, for the facts about one
  thing.
- A Keyboard shortcuts sheet with a search, the same in every app.
- What's new can show a version as its changelog writes it: the opening line, then each
  group of changes as a plain list.
- About can carry a line under the app's name, who made it, and a Credits link.
- A search field in a sheet's title row has the focus when the sheet opens.
- A menu can open under its button with their right edges in line, for a menu button at the
  end of a bar.
- A note and a paragraph can hold a bold lead and links the app writes, and keep them when
  the text size or the theme changes.
- A status line can carry an icon of its own, such as a folder beside where files are saved.
- A pane in the panel colour, for the side of a split view, with hairlines on the edges
  asked for, and the padding inside a pane.
- A sheet opened just as another closes no longer crashes, and a sheet removed while it is
  open no longer leaves the window dimmed.
- A question asked from inside a sheet, such as "Add a second customer of that name?", takes
  the sheet's place, and Cancel brings the sheet back with what was typed in it.
- A sheet widens to fit long button names in its foot instead of cutting them.
- Settings can be given taller pages, for an app whose tallest page needs the room.
- A list row can sit flush, its words in line with the section around it, for rows that only
  show something.
- The field check names a number box once, not again for the text inside it.
- Icon tiles, and the app's mark with its name for an app whose toolbar carries it in place
  of a rail.

- Scroll bars reach the edge of the window, so with the window maximized the pointer pushed
  against the edge of the screen lands on them and can drag them.
- Size of text and controls: a setting of 100%, 110%, 125% or 150% that makes everything in
  the app larger, on top of the size set on the desktop. It applies at once, with no restart.
- A change of text size, from the desktop or from the app, now reaches windows that are
  already open: spacing, margins and the sizes of every part follow straight away.
- Menus, tooltips, list popups and toasts float on a soft shadow. On desktops that cannot
  show it they keep a plain edge.
- Settings, What's new, About and Report a problem are ready-made sheets that look and read
  the same in every app. Settings has a search, and an Appearance page with the theme and
  the size of text and controls.
- Dropping files: while files are held over a window it says what letting go will do, or
  that it cannot take them.
- Long or slow work can show that it is still alive, how fast it is going, and how long it
  will take in plain words such as "about 6 hours".
- Questions, forms and messages always open inside the window. Only opening and saving files
  and printing use the system's own dialogs; a check reports any other dialog window.
- Fixed: a short settings page or sheet no longer shows a scroll bar; the line beside a
  sheet's buttons sits level with them; a sheet taller than its window scrolls instead of
  squeezing its rows.

## 0.1.0 (unreleased)

First version: one shared look for Ktechpit's desktop apps.

- Two moods: Refined, calm and at home on the desktop, and Stage, the darker look for media
  apps with heavier titles and rounded buttons.
- Light and dark, following the desktop while the app runs.
- Each app brings one colour of its own; buttons, links, selection and the focus ring are
  worked out from it so text on them stays readable in both themes. Apps whose colour is red
  show errors in magenta, so an error never looks like the app's own colour.
- Text follows the size set on the desktop, and the whole layout grows with it. Body text is
  never smaller than 10 pt.
- The parts: buttons (main, quiet, flat, link, destructive, icon only, with a menu, busy),
  text fields with their label, help and error, drop-down lists, search, segmented choices,
  switches, tick boxes and radio buttons, list rows, tables, cards and number cards, badges
  and the Pro mark, progress ring and bar, empty states, status lines, paths and long names
  cut with the whole text in a tooltip, tabs, a side rail that folds to icons in a narrow
  window, a toolbar that folds into a More menu, sheets, menus, toasts with Undo, tooltips
  that show the key, and key caps.
- Every part shows where the keyboard is, and can be used with the keyboard alone.
- A gallery app that shows every part in every state, with switches for theme, mood, app
  colour and text size.
- Checks an app can run on its own screens: buttons that do nothing, icon buttons without a
  tooltip, fields without a name, text that is cut off, parts that overlap, and sheets
  without a Close button.
