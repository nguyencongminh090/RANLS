---
paths:
  - "src/ui/**"
  - "src/main_window.*"
  - "src/resources/**"
  - "docs/design/**"
  - "features/**"
---

# UI design rules

## No separator chains ("A · B · C")

Do not join separate pieces of information into one line with a separator glyph: `·` `•` `‧` `∙`
`|` or a spaced period (` . `). This covers labels, the status bar, tab and section titles, button
text, tooltips, placeholders, accessible names, translations, mockups and design-doc diagrams.

Give each piece of information its own place instead:

| You have | Build it as |
|---|---|
| Several status values | One widget per value in a `Gtk::Box`; CSS spacing, or a `Gtk::Separator` |
| A title and a count | `Move Log (12)`, or a separate count badge |
| A name and a qualifier | Primary label, with a dimmed secondary label beside or below it |
| Several data fields | Columns (`Gtk::ColumnView`) or label/value rows (`Gtk::Grid`) |
| Several hints in a placeholder | A short placeholder; list the hints in the popup content |
| A single string (accessible name, tooltip) | A phrase with commas, or one line per item |

```cpp
// No: one label carrying three facts
status.set_label(engine + " · " + rule + " · " + move);

// Yes: three labels, spaced by the container
auto* bar = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
for (auto* label : {&engineLabel_, &ruleLabel_, &moveLabel_}) bar->append(*label);
```

Replacing the glyph with another one (`-`, `/`, `—`) is the same chain and does not satisfy the rule.

When an i18n string changes, update its key and every catalog in `src/resources/lang/`.

Some older strings still use ` — ` joins (`palette_catalog.cpp`, `command_dispatcher.cpp`) and space runs
(`prefixHelp()`), and design docs still use `·`. Do not copy them; convert one only when the task covers it.
