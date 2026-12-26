#!/usr/bin/env python3
"""Exercise the same DMT surfaces in GTK 4 and libadwaita."""

import argparse
import os

import gi

gi.require_version("Gtk", "4.0")
gi.require_version("Gdk", "4.0")
from gi.repository import Gdk, Gio, GLib, Gtk


def plain_settings():
    settings = Gtk.Grid(column_spacing=12, row_spacing=8)
    title = Gtk.Entry(text="DMT design studies", hexpand=True)
    accent = Gtk.DropDown.new_from_strings(["System accent", "Indigo", "Sage"])
    count = Gtk.SpinButton.new_with_range(1, 100, 1)
    count.set_value(12)
    local = Gtk.CheckButton(label="Local", active=True)
    shared = Gtk.CheckButton(label="Shared", group=local)
    profile = Gtk.Box(spacing=8)
    profile.append(local)
    profile.append(shared)
    for index, (text, control) in enumerate((
        ("_Name", title), ("_Accent", accent), ("_Items", count), ("_Profile", profile),
    )):
        label = Gtk.Label(label=text, use_underline=True, xalign=0)
        label.set_mnemonic_widget(local if control is profile else control)
        settings.attach(label, 0, index, 1, 1)
        settings.attach(control, 1, index, 1, 1)
    settings.attach(Gtk.CheckButton(label="Show quick actions", active=True), 0, 4, 2, 1)
    return Gtk.Frame(label="Workspace settings", child=settings)


def adwaita_settings(adw):
    settings = adw.PreferencesGroup(title="Workspace settings")
    settings.add(adw.EntryRow(title="Name", text="DMT design studies"))
    settings.add(adw.ComboRow(title="Accent", model=Gtk.StringList.new(["System accent", "Indigo", "Sage"])))
    count = adw.SpinRow.new_with_range(1, 100, 1)
    count.set_title("Items")
    count.set_value(12)
    settings.add(count)
    settings.add(adw.SwitchRow(title="Show quick actions", active=True))
    return settings


def history_page():
    entries = Gtk.ListBox()
    entries.add_css_class("boxed-list")
    for number in range(1, 25):
        status = "Draft" if number % 3 == 1 else "Ready"
        label = Gtk.Label(label=f"Workspace {number}   ·   {status}", xalign=0)
        label.set_margin_start(10)
        label.set_margin_top(6)
        label.set_margin_bottom(6)
        entries.append(label)
    entries.select_row(entries.get_row_at_index(2))
    return Gtk.ScrolledWindow(child=entries)


def save_dialog(window, adw):
    title = "Save workspace?"
    body = "Apply these sample changes to the workspace?"
    if adw:
        dialog = adw.AlertDialog(heading=title, body=body)
        dialog.add_response("cancel", "Cancel")
        dialog.add_response("save", "Save")
        dialog.set_response_appearance("save", adw.ResponseAppearance.SUGGESTED)
        dialog.set_default_response("save")
        dialog.set_close_response("cancel")
        dialog.present(window)
    else:
        dialog = Gtk.AlertDialog(message=title, detail=body, modal=True, buttons=["Cancel", "Save"])
        dialog.set_cancel_button(0)
        dialog.set_default_button(1)
        dialog.show(window)


def overview_page(window, adw):
    content = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12)
    content.set_margin_top(16)
    content.set_margin_bottom(16)
    content.set_margin_start(16)
    content.set_margin_end(16)
    content.append(adwaita_settings(adw) if adw else plain_settings())

    intensity = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, 0, 100, 1)
    intensity.set_value(65)
    intensity_label = Gtk.Label(label="_Intensity", xalign=0, use_underline=True)
    intensity_label.set_mnemonic_widget(intensity)
    content.append(intensity_label)
    content.append(intensity)
    content.append(Gtk.ProgressBar(fraction=0.65, show_text=True))

    actions = Gtk.Box(spacing=8)
    pin = Gtk.ToggleButton(label="Pinned", active=True)
    pin.set_tooltip_text("Keep this workspace pinned")
    actions.append(pin)
    actions.append(Gtk.Button(label="Unavailable", sensitive=False))
    save = Gtk.Button(label="Save workspace")
    save.add_css_class("suggested-action")
    save.connect("clicked", lambda *_: save_dialog(window, adw))
    actions.append(save)
    content.append(actions)
    return Gtk.ScrolledWindow(child=content)


def activate(app, adw, smoke):
    name = "GTK 4 + libadwaita" if adw else "GTK 4"
    window = adw.ApplicationWindow(application=app) if adw else Gtk.ApplicationWindow(application=app)
    window.set_title(f"DMT Gallery · {name}" + (" (Flatpak)" if os.getenv("FLATPAK_ID") else ""))
    window.set_default_size(710, 650)

    header = adw.HeaderBar() if adw else Gtk.HeaderBar()
    menu = Gio.Menu()
    menu.append("Save workspace", "win.save")
    views = Gio.Menu()
    views.append("Show overview", "win.overview")
    views.append("Show history", "win.history")
    menu.append_submenu("View", views)
    header.pack_end(Gtk.MenuButton(icon_name="open-menu-symbolic", menu_model=menu, tooltip_text="Options"))

    overview = overview_page(window, adw)
    history = history_page()
    if adw:
        toolbar = adw.ToolbarView()
        stack = adw.ViewStack()
        stack.add_titled_with_icon(overview, "overview", "Overview", "view-grid-symbolic")
        stack.add_titled_with_icon(history, "history", "History", "document-open-recent-symbolic")
        header.set_title_widget(adw.ViewSwitcher(stack=stack))
        toolbar.add_top_bar(header)
        toolbar.set_content(stack)
        window.set_content(toolbar)
    else:
        stack = Gtk.Notebook()
        stack.append_page(overview, Gtk.Label(label="Overview"))
        stack.append_page(history, Gtk.Label(label="History"))
        window.set_titlebar(header)
        window.set_child(stack)

    def show_page(name, page):
        if adw:
            stack.set_visible_child_name(name)
        else:
            stack.set_current_page(page)

    for name, callback in (
        ("save", lambda: save_dialog(window, adw)),
        ("overview", lambda: show_page("overview", 0)),
        ("history", lambda: show_page("history", 1)),
    ):
        action = Gio.SimpleAction.new(name, None)
        action.connect("activate", lambda _action, _parameter, run=callback: run())
        window.add_action(action)

    window.present()
    if smoke:
        print(f"Display backend: {Gdk.Display.get_default().__gtype__.name}", flush=True)
        save_dialog(window, adw)
        GLib.timeout_add(450, app.quit)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--adwaita", action="store_true", help="use libadwaita components")
    parser.add_argument("--smoke", action="store_true", help="open a window briefly, then exit")
    args = parser.parse_args()
    adw = None
    if args.adwaita:
        gi.require_version("Adw", "1")
        from gi.repository import Adw
        adw = Adw

    application_type = adw.Application if adw else Gtk.Application
    suffix = "Adwaita" if adw else "Gtk4"
    app_id = os.getenv("FLATPAK_ID") or f"io.github.Neikon.DMT.Gallery.{suffix}"
    app = application_type(application_id=app_id, flags=Gio.ApplicationFlags.NON_UNIQUE)
    app.connect("activate", activate, adw, args.smoke)
    return app.run([])


if __name__ == "__main__":
    raise SystemExit(main())
