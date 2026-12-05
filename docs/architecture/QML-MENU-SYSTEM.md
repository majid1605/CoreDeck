# CoreDeck QML Menu System

CoreDeck menus are rendered by CoreDeck-owned QML components. The application does not use Qt Quick Controls `Menu`, `MenuItem`, or `MenuSeparator` for its application menus.

## Components

- `CoreDeckMenu.qml` is the shared popup surface. It owns the menu palette, padding, size, focus, dismissal policy, and coordinate-aware opening method.
- `CoreDeckMenuItem.qml` is the action row. It supports enabled/disabled states, check marks, shortcut hints, destructive styling, and emits `triggered` for the action handler.
- `CoreDeckMenuSeparator.qml` provides the shared divider.
- `CoreDeckSubmenu.qml` renders a submenu row and opens a second CoreDeckMenu. It flips to the left when the right edge would overflow the window and clamps vertically.

## Positioning contract

Context-menu callers pass coordinates in `contentRoot` space. `Main.qml` forwards those coordinates to `CoreDeckMenu.openAt(contentRoot, x, y)`. The menu maps the anchor into `Overlay.overlay` coordinates, clamps the popup to an 8 px window margin, and opens it as `Popup.Item` in the same scene. This avoids mixing page-local and window coordinates and avoids a separate native popup window.

Submenus map their own row into the same overlay coordinate space, prefer the right side, flip left when needed, and clamp to the overlay bounds.

## Design contract

All menu surfaces, borders, text, hover, muted, accent, and danger colours are passed from the active application theme. The menu row height is 34 px, menu width is 236 px, and the surface uses the same compact radius and border treatment as the rest of the CoreDeck panels.

## Verification

The `qml_components` test parses the application QML, instantiates the menu primitives and instance context menu, and checks that application menu code uses the custom overlay-opening API rather than the stock Controls menu types.
