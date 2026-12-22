// NAME-03: the app icon is bundled in the GResource and used by the About dialog.
// Self-skips with no display server (main() is in test_ui07_pv_view_rows.cpp).
#include "vendor/doctest.h"

#include <gtkmm.h>

#include "ui/about_dialog.h"

#include <string>
#include <vector>

namespace {

bool hasImageNamed(GtkWidget *root, const std::string &name)
{
    if (GTK_IS_IMAGE(root)) {
        const char *n = gtk_image_get_icon_name(GTK_IMAGE(root));
        if (n && name == n) return true;
    }
    for (GtkWidget *c = gtk_widget_get_first_child(root); c;
         c = gtk_widget_get_next_sibling(c))
        if (hasImageNamed(c, name)) return true;
    return false;
}

}  // namespace

TEST_CASE("NAME-03: the app icon resolves from the bundled resources")
{
    if (!gtk_init_check()) return;

    // A private theme with no directories: the display's theme would prefer a
    // copy installed on this machine (e.g. ~/.local/share/icons).
    auto theme = Gtk::IconTheme::create();
    theme->set_search_path(std::vector<std::string>{});
    theme->add_resource_path("/org/ranls/icons");

    auto paintable = theme->lookup_icon("com.ranls.gui", 64);
    REQUIRE(paintable);
    auto file = paintable->get_file();
    REQUIRE(file);
    CHECK(file->get_uri() ==
          "resource:///org/ranls/icons/scalable/apps/com.ranls.gui.svg");

    // The SVG must also decode, not only be listed.
    CHECK_NOTHROW(Gdk::Texture::create_from_resource(
        "/org/ranls/icons/scalable/apps/com.ranls.gui.svg"));
}

TEST_CASE("NAME-03: AboutDialog shows the app icon")
{
    if (!gtk_init_check()) return;

    Gtk::Window parent;
    AboutDialog dialog{parent};

    CHECK(hasImageNamed(GTK_WIDGET(dialog.gobj()), "com.ranls.gui"));
}
