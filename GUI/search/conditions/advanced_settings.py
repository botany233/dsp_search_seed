from decimal import Decimal
from math import isfinite

from PySide6.QtWidgets import QFormLayout, QHBoxLayout
from qfluentwidgets import BodyLabel, ComboBox, LineEdit, MessageBoxBase, SpinBox, SubtitleLabel, setFont

from config.cfg_dict_tying import VeinsName
from language import tr, tr_domain
from ... import star_types, planet_types, singularity
from ...Compoents.multicombobox import MultiComboBox
from .fields import (
    SettingsTreeLeave, dsp_level, liquid, moon_parent_planet_types, moon_parent_singularity,
    moon_planet_types, moon_singularity,
)
from .settings import SettingsWindow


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


def condition_summaries(node, kind, endpoint=False):
    if not node.checked:
        return [[("", advanced("disabled"))]]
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
    if node.satisfy_num > 1 or endpoint:
        title = advanced("max_connections") if endpoint else label("satisfy_num")
        parts.append((title, str(node.satisfy_num)))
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
    summaries = [parts.copy() or [("", tr("search.condition_tree.no_limit"))]]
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
    def __init__(self, parent, node, kind, title, endpoint=False):
        super().__init__(parent)
        self.node = node
        self.kind = kind
        self.inputs = {}
        self.ranges = {}
        self.minerals = {}
        self.widget.setMinimumWidth(460)
        self.yesButton.setText(tr("common.confirm"))
        self.cancelButton.setText(tr("common.cancel"))
        self.viewLayout.addWidget(SubtitleLabel(title))
        self.form = QFormLayout()
        self.form.setHorizontalSpacing(16)
        self.form.setVerticalSpacing(8)
        self.viewLayout.addLayout(self.form)
        if kind == "star":
            self.multi("star_type", "star_type", "star_types", star_types)
            self.number("lumino_level", label("lumino"), node.lumino_level, 0)
            self.number("distance_level", label("distance"), node.distance_level, -1)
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
        for key in (("base", "nest") if kind == "star" else ("base",)):
            row = QHBoxLayout()
            row.setSpacing(8)
            bounds = []
            for side, caption in (("min", "minimum"), ("max", "maximum")):
                spin = SpinBox()
                spin.setSymbolVisible(False)
                spin.setRange(0, 255)
                spin.setValue(getattr(node, f"{side}_{key}_num"))
                row.addWidget(BodyLabel(advanced(caption)))
                row.addWidget(spin, 1)
                bounds.append(spin)
            self.ranges[key] = bounds
            self.form.addRow(BodyLabel(advanced(key)), row)
        self.integer("satisfy_num", advanced("max_connections") if endpoint else label("satisfy_num"), 65535)
        buttons = QHBoxLayout()
        scope = "star" if kind == "star" else "planet"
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
        self.warning.hide()
        self.viewLayout.addWidget(self.warning)

    def edit_minerals(self, button):
        dialog = SettingsWindow(self, button)
        dialog.exec()
        dialog.deleteLater()

    def integer(self, key, title, maximum):
        spin = SpinBox()
        spin.setSymbolVisible(False)
        spin.setRange(1, maximum)
        spin.setValue(getattr(self.node, key))
        self.form.addRow(BodyLabel(title), spin)
        self.inputs[key] = spin.value
        return spin

    def number(self, key, title, value, default=None, maximum=None):
        box = LineEdit()
        if value != default:
            box.setText(str(value))
        if default is not None:
            box.setPlaceholderText(tr("search.condition_tree.no_limit"))
        self.form.addRow(BodyLabel(title), box)

        def read():
            if not box.text().strip() and default is not None:
                return default
            try:
                number = float(box.text())
                if isfinite(number) and number >= 0 and (maximum is None or number <= maximum):
                    return number
            except ValueError:
                pass
            box.setFocus()
            raise ValueError(f"{title} · {tr('common.invalid_number')}")
        self.inputs[key] = read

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

    def validate(self):
        try:
            changes = {key: read() for key, read in self.inputs.items()}
            for key, (lower, upper) in self.ranges.items():
                if lower.value() > upper.value():
                    lower.setFocus()
                    raise ValueError(advanced("invalid_range").format(name=advanced(key)))
                changes[f"min_{key}_num"] = lower.value()
                changes[f"max_{key}_num"] = upper.value()
        except ValueError as error:
            self.warning.setText(str(error))
            self.warning.show()
            return False
        for key, value in (changes | self.minerals).items():
            setattr(self.node, key, value)
        return True
