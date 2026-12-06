from decimal import Decimal
from math import isfinite

from PySide6.QtCore import Qt
from PySide6.QtWidgets import QFormLayout, QHBoxLayout
from qfluentwidgets import BodyLabel, ComboBox, LineEdit, MessageBoxBase, SubtitleLabel, setFont

from config.cfg_dict_tying import VeinsName
from language import tr, tr_domain
from ... import star_types, planet_types, singularity
from ...Compoents.Widgets.labels import HelpLabel
from ...Compoents.multicombobox import MultiComboBox
from .fields import (
    SettingsTreeLeave, dsp_level, liquid, moon_parent_planet_types, moon_parent_singularity,
    moon_planet_types, moon_singularity,
)
from .settings import SettingsWindow, validate_on_finish


def advanced(key):
    return tr(f"search.advanced.{key}")


def label(key):
    return tr(f"search.condition_tree.labels.{key}")


def format_reserve(value):
    if value < 1000:
        return str(value)
    rounded = Decimal(format(Decimal(value), ".3g"))
    units = ("", "k", "M", "G", "T", "P", "E")
    index = min(rounded.adjusted() // 3, len(units) - 1)
    return f"{rounded.scaleb(-3 * index):f}{units[index]}"


def condition_summaries(node, kind, endpoint=False, has_index_range=False):
    count = (advanced("max_connections") if endpoint else label("satisfy_num"), str(node.satisfy_num))
    if not node.checked:
        return [[("", advanced("disabled")), count]]
    parts = []
    compact_groups = []
    selected_count = tr("search.condition_tree.selected_count")
    if kind == "star":
        values = [("star_type", "star_types", node.star_type)]
    else:
        values = [("planet_type", "planet_types", node.planet_type),
                  ("singularity", "singularity", node.singularity),
                  ("liquid", "liquids", [node.liquid_type]),
                  ("dsp_level", "dsp_levels", [node.dsp_level])]
    for key, domain, selected in values:
        names = [tr_domain(domain, value) for value in selected if value != "无限制"]
        if names:
            if key in ("liquid", "dsp_level"):
                parts.append((names[0], ""))
                continue
            title = label(key)
            if len(names) > 1:
                compact_groups.append([(len(parts), (title, selected_count.format(count=len(names))))])
            parts.append((title, " / ".join(names)))
    if kind == "star":
        if node.lumino_level > 0:
            parts.append((advanced("brightness"), f"≥ {node.lumino_level:g}"))
        if node.distance_level >= 0:
            parts.append((advanced("star_distance"), f"≤ {node.distance_level:g} {advanced('light_year')}"))
    for name in (("base", "nest") if kind == "star" else ("base",)):
        lo, hi = getattr(node, f"min_{name}_num"), getattr(node, f"max_{name}_num")
        if lo or hi < 255:
            limits = f"{lo}–{hi}" if lo and hi < 255 else f"≥ {lo}" if lo else f"≤ {hi}"
            parts.append((advanced(f"dark_fog_{name}"), limits))
    if has_index_range and (node.first_number, node.last_number) != (1, node.max_number):
        value = f"[{node.first_number}, {node.last_number}]" if node.first_number <= node.last_number else advanced("empty_range")
        parts.append((advanced(f"{kind}_index"), value))
    parts.append(count)
    compact_minerals = []
    for key in ("veins_point", "veins_amount"):
        minerals = getattr(node, f"{key}_condition")
        names = []
        for field, name in VeinsName():
            value = getattr(minerals, field)
            if value:
                amount = str(value)
                if key == "veins_amount":
                    amount = f"{value / 25000:.3f}/s" if field == "oil" else format_reserve(value)
                names.append(f"{tr_domain('veins', name)} ≥ {amount}")
        if names:
            title = tr(f"search.condition_tree.buttons.{key}")
            compact_minerals.append((len(parts), (title, selected_count.format(count=len(names)))))
            parts.append((title, " / ".join(names)))
    if compact_minerals:
        compact_groups.append(compact_minerals)
    summaries = [parts.copy()]
    for group in compact_groups:
        for index, compact in group:
            parts[index] = compact
        summaries.append(parts.copy())
    return summaries


class DialogMultiComboBox(MultiComboBox):
    def save_config(self):
        # Keep selections in the control until the dialog is confirmed.
        pass


class AdvancedSettingsWindow(MessageBoxBase):
    def __init__(self, parent, node, kind, title, endpoint=False, has_index_range=False):
        super().__init__(parent)
        self.node = node
        self.kind = kind
        self.inputs = {}
        self.ranges = {}
        self.minerals = {}
        self.widget.setMinimumWidth(460)
        self.widget.setFocusPolicy(Qt.ClickFocus)
        self.yesButton.setText(tr("common.confirm"))
        self.cancelButton.setText(tr("common.cancel"))
        scope = "star" if kind == "star" else "planet"
        help_lines = [advanced(f"help.{scope}")]
        if has_index_range:
            help_lines.append(advanced(f"help.{kind}_index").format(max_number=node.max_number))
        if endpoint:
            count_help = "max_connections"
        elif kind == "planet" and has_index_range:
            count_help = "system_planet_count"
        else:
            count_help = f"{kind}_count"
        help_lines.extend((advanced(f"help.{count_help}"), advanced(f"help.{scope}_minerals")))
        title_layout = QHBoxLayout()
        title_layout.addWidget(SubtitleLabel(title))
        title_layout.addWidget(HelpLabel("\n".join(help_lines), fit_to_screen=True))
        title_layout.addStretch()
        self.viewLayout.addLayout(title_layout)
        self.form = QFormLayout()
        self.form.setHorizontalSpacing(16)
        self.form.setVerticalSpacing(8)
        self.viewLayout.addLayout(self.form)
        if kind == "star":
            self.multi("star_type", "star_type", "star_types", star_types)
            self.form.addRow(BodyLabel(label("lumino")), self.number("lumino_level", float, 0, default=0.0, hide_default=True))
            self.form.addRow(BodyLabel(label("distance")), self.number("distance_level", float, 0, default=-1.0, hide_default=True))
        else:
            types, traits = planet_types, singularity
            if kind == "moon":
                types, traits = moon_planet_types, moon_singularity
            elif node.moon_conditions:
                types, traits = moon_parent_planet_types, moon_parent_singularity
            self.multi("planet_type", "planet_type", "planet_types", types)
            self.multi("singularity", "singularity", "singularity", traits)
            self.choice("liquid_type", label("liquid"), liquid, lambda v: tr_domain("liquids", v))
            self.choice("dsp_level", label("dsp_level"), dsp_level, lambda v: tr_domain("dsp_levels", v))
        ranges = {"base": ("min_base_num", "max_base_num")}
        if kind == "star":
            ranges["nest"] = ("min_nest_num", "max_nest_num")
        index_key = f"{kind}_index"
        if has_index_range:
            ranges[index_key] = ("first_number", "last_number")
        for key, fields in ranges.items():
            row = QHBoxLayout()
            row.setSpacing(8)
            captions = ("index_start", "index_end") if key == index_key else ("minimum", "maximum")
            limits = (1, node.max_number) if key == index_key else (0, 255)
            for field, caption, default in zip(fields, captions, limits):
                box = self.number(field, int, *limits, default=default)
                row.addWidget(BodyLabel(advanced(caption)))
                row.addWidget(box, 1)
                box.editingFinished.connect(self.validate_ranges)
            self.ranges[key] = fields
            self.form.addRow(BodyLabel(advanced(key)), row)
        title = advanced("max_connections") if endpoint else label("satisfy_num")
        self.form.addRow(BodyLabel(title), self.number("satisfy_num", int, 1, 65535, default=1))
        buttons = QHBoxLayout()
        draft = node.model_copy()
        for key in ("veins_point", "veins_amount"):
            field = f"{key}_condition"
            setattr(draft, field, getattr(node, field).model_copy())
            button = SettingsTreeLeave(
                buttonText=tr(f"search.condition_tree.buttons.{key}"), items=VeinsName().model_dump(),
                config_obj=draft, config_key=field,
                display_title=tr(f"search.condition_tree.settings.{scope}_{key}_title"),
                description=tr(f"search.condition_tree.settings.{scope}_{key}_description"),
            )
            button.settingsButton.clicked.disconnect(button._createSettingsWindow)
            button.settingsButton.clicked.connect(lambda checked=False, b=button: self.edit_minerals(b))
            buttons.addWidget(button)
            self.minerals[field] = getattr(draft, field)
        self.viewLayout.addLayout(buttons)
        self.warning = BodyLabel()
        self.warning.setTextColor("#c42b1c", "#ff99a4")
        self.warning.setWordWrap(True)
        # Keep the confirm button in place when focus loss hides the warning.
        policy = self.warning.sizePolicy()
        policy.setRetainSizeWhenHidden(True)
        self.warning.setSizePolicy(policy)
        self.warning.hide()
        self.viewLayout.addWidget(self.warning)

    def edit_minerals(self, button):
        dialog = SettingsWindow(self, button)
        dialog.exec()
        dialog.deleteLater()

    def number(self, key, convert, minimum, maximum=None, *, default, hide_default=False):
        box = LineEdit()
        value = getattr(self.node, key)
        if hide_default:
            box.setPlaceholderText(tr("search.condition_tree.no_limit"))
        if not hide_default or value != default:
            box.setText(str(value))

        def read():
            text = box.text().strip()
            if not text:
                if not hide_default:
                    box.setText(str(default))
                return default
            try:
                value = convert(text)
            except ValueError:
                raise ValueError(tr("common.invalid_number")) from None
            if isinstance(value, float) and not isfinite(value):
                raise ValueError(tr("common.invalid_number"))
            if value < minimum:
                raise ValueError(tr("common.min_value").format(value=minimum))
            if maximum is not None and value > maximum:
                raise ValueError(tr("common.max_value").format(value=maximum))
            return value

        self.inputs[key] = validate_on_finish(box, read)
        return box

    def choice(self, key, title, values, translate, current=None):
        box = ComboBox()
        box.addItems([translate(v) for v in values])
        box.setCurrentIndex(values.index(current if current is not None else getattr(self.node, key)))
        self.form.addRow(BodyLabel(title), box)
        self.inputs[key] = lambda: values[box.currentIndex()]
        return box

    def multi(self, key, caption, domain, values):
        box = DialogMultiComboBox(key, self.node, domain=domain)
        setFont(box)
        box.addItems(values)
        box.load_config()
        self.form.addRow(BodyLabel(label(caption)), box)
        self.inputs[key] = lambda: [v for v in values if v in box.selected_values]

    def validate_ranges(self):
        for key, (lower, upper) in self.ranges.items():
            try:
                reversed_bounds = self.inputs[lower]() > self.inputs[upper]()
            except ValueError:
                continue  # Individual fields already show their errors.
            if reversed_bounds:
                self.warning.setText(advanced("invalid_range").format(name=advanced(key)))
                self.warning.show()
                return False
        self.warning.hide()
        return True

    def validate(self):
        try:
            changes = {key: read() for key, read in self.inputs.items()}
        except ValueError:
            return False
        if not self.validate_ranges():
            return False
        for key, value in (changes | self.minerals).items():
            setattr(self.node, key, value)
        return True
