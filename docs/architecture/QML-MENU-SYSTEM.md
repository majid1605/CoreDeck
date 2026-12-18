# CoreDeck QML Menu System

CoreDeck application menus are rendered by CoreDeck-owned Qt Quick items. They do not use Qt Quick Controls `Menu`, `MenuItem`, `MenuSeparator`, or `Popup`.

## Components

- `CoreDeckMenu.qml` is a plain QML `Item` that renders the menu surface and its content. It owns palette, size, focus, open/close state, and pointer-anchor placement.
- `CoreDeckMenuItem.qml` is the action row. It supports enabled/disabled states, check marks, shortcut hints, destructive styling, keyboard activation, accessibility metadata, and emits `triggered`.
- `CoreDeckMenuSeparator.qml` provides the shared divider.
- `CoreDeckSubmenu.qml` renders a submenu row and positions a second `CoreDeckMenu` next to it. It flips sides when the preferred side would overflow the window.

## Window-level menu layer

`Main.qml` owns one unscaled `windowPopupLayer` that covers the ApplicationWindow content area. Every menu is explicitly parented to this layer, including menus created inside profile/server delegates and the instance context menu. This prevents a menu from inheriting a delegate's clipping, transforms, or layout coordinates.

Context-menu callers report the pointer position in `contentRoot` coordinates. `CoreDeckMenu.openAt(contentRoot, x, y)` maps that anchor directly into `windowPopupLayer` coordinates, clamps the menu to an 8 px window margin, and then makes the menu visible. There is no Popup positioning or platform popup implementation in this path.

The layer tracks the number of open menus, dismisses all menus on an outside click or Escape, and keeps menu surfaces above the page content. Submenus map their own row into the same layer, prefer the trailing side, flip when necessary, and clamp vertically.

## Interaction and design contract

Menu colours come from the active application theme. Menu rows are 34 px high, the menu width is 236 px, and the surface uses the same compact radius and border treatment as CoreDeck panels. Keyboard focus, Enter/Space activation, Escape dismissal, RTL mirroring, and submenu direction are supported.

## Verification

The `qml_components` test parses the application QML, instantiates the custom menu primitives and instance context menu, checks that the shared menu is a plain QML item, and rejects regressions to stock menu or Popup components.
