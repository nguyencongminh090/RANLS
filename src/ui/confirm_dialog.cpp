#include "ui/confirm_dialog.h"

#include "i18n/i18n.h"

Gtk::MessageDialog *makeDiscardConfirmDialog(Gtk::Window &parent, const Glib::ustring &action)
{
    auto *dialog = new Gtk::MessageDialog(
        parent,
        i18n::format(i18n::tr("%s will discard the current game (board, move history, and variation tree). Continue?"),
                     action.c_str()),
        /*use_markup=*/false,
        Gtk::MessageType::WARNING,
        Gtk::ButtonsType::NONE,
        /*modal=*/true);
    dialog->add_css_class("workspace-dialog");
    // No left of Yes, matching GTK's own YES_NO order. Deliberately no default response.
    dialog->add_button(i18n::tr("No"), Gtk::ResponseType::NO);
    dialog->add_button(i18n::tr("Yes"), Gtk::ResponseType::YES)->add_css_class("destructive-action");
    dialog->set_secondary_text(i18n::tr("This cannot be undone."));
    return dialog;
}

Gtk::MessageDialog *makeForceStopDialog(Gtk::Window &parent)
{
    auto *dialog = new Gtk::MessageDialog(parent, i18n::tr("Force the engine to stop?"),
                                          /*use_markup=*/false, Gtk::MessageType::WARNING,
                                          Gtk::ButtonsType::NONE, /*modal=*/true);
    dialog->add_css_class("workspace-dialog");
    dialog->add_button(i18n::tr("Continue waiting"), Gtk::ResponseType::NO);
    dialog->add_button(i18n::tr("Force stop"), Gtk::ResponseType::YES)->add_css_class("destructive-action");
    dialog->set_secondary_text(i18n::tr("Database changes that were not saved will be lost. If the engine is "
                                        "saving right now, the database file may be damaged."));
    return dialog;
}
