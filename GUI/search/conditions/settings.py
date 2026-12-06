from math import isfinite

from PySide6.QtCore import Qt
from PySide6.QtWidgets import QGridLayout, QHBoxLayout
from qfluentwidgets import MessageBoxBase, TitleLabel, CaptionLabel

from ...Compoents.Widgets.labels import HelpLabel
from ...Compoents.Widgets.line_edit import LabelWithLimitLineEdit
from config import cfg
from language import tr, tr_domain
from .fields import SettingsTreeLeave


def validate_on_finish(box, read):
    """Show the error in the editor and keep it pending until the user edits again."""
    placeholder = box.placeholderText()
    error = None

    def reset_error():
        nonlocal error
        error = None
        box.setPlaceholderText(placeholder)

    def checked_value():
        nonlocal error
        if error is None:
            try:
                return read()
            except ValueError as exc:
                error = str(exc)
                box.clear()
                box.setPlaceholderText(error)
        raise ValueError(error)

    def finished():
        try:
            checked_value()
        except ValueError:
            pass  # The placeholder already displays the validation error.

    box.textEdited.connect(reset_error)
    box.editingFinished.connect(finished)
    return checked_value


class SettingsWindow(MessageBoxBase):
    def __init__(self, parent, context: SettingsTreeLeave):
        super().__init__(parent)
        self.context = context
        self.condition = getattr(context.config_obj, context.config_key)
        self.line_edits = []
        self.advanced = cfg.config.condition_mode == "advanced"
        if self.advanced:
            self.widget.setFocusPolicy(Qt.ClickFocus)

        self.yesButton.setText(tr("common.confirm"))
        self.cancelButton.setText(tr("common.cancel"))
        self.widget.setMinimumWidth(720)

        self.titleLabel = TitleLabel(context.display_title, self)
        titleLayout = QHBoxLayout()
        titleLayout.addWidget(self.titleLabel)
        titleLayout.addWidget(HelpLabel(tr("search.condition_tree.settings.vein_terms_help")))
        titleLayout.addStretch()
        self.viewLayout.addLayout(titleLayout)
        if context.description is not None:
            self.subtitleLabel = CaptionLabel(context.description, self)
            self.subtitleLabel.setWordWrap(True)
            self.viewLayout.addWidget(self.subtitleLabel)

        self.settingsLayout = QGridLayout()
        self.settingsLayout.setHorizontalSpacing(12)
        self.settingsLayout.setVerticalSpacing(12)
        self._addItems()
        self.viewLayout.addLayout(self.settingsLayout)

        self.warningLabel = CaptionLabel(self)
        if self.advanced:
            self.warningLabel.setTextColor("#c42b1c", "#ff99a4")
            self.warningLabel.hide()
        self.warningLabel.setWordWrap(True)
        self.viewLayout.addWidget(self.warningLabel)

    def _addItems(self):
        is_veins_amount = self.context.config_key == "veins_amount_condition"
        for index, (veins_key, item) in enumerate(self.context.items.items()):
            type_input = "int"
            if is_veins_amount and veins_key == "oil":
                type_input = "liquid_float"
                display_item = tr("search.condition_tree.settings.oil_rate_label")
            else:
                display_item = tr_domain("veins", item)

            line_edit = LabelWithLimitLineEdit(
                veins_key,
                self.condition,
                label=display_item,
                type_input=type_input,
                min_value=0,
                default_value=0,
            )
            # Validate and save together on confirmation instead of on focus loss.
            line_edit.editingFinished.disconnect(line_edit._on_text_edited)
            if type_input == "liquid_float" and self.condition.oil:
                line_edit.setText(f"{self.condition.oil / 25000:.3f}")
            line_edit.setMinimumWidth(200)
            def read(editor=line_edit):
                return self._value(editor)

            self.line_edits.append((line_edit, validate_on_finish(line_edit, read) if self.advanced else read))
            self.settingsLayout.addWidget(line_edit, index // 3, index % 3)

        for column in range(3):
            self.settingsLayout.setColumnStretch(column, 1)

    def _value(self, line_edit):
        text = line_edit.text().strip()
        value = line_edit._type_convert(text) if text else 0
        if value is None:
            raise ValueError(tr("common.invalid_number"))
        if value < 0:
            raise ValueError(tr("common.min_value").format(value=0))
        if line_edit.type_input == "liquid_float":
            if text == f"{self.condition.oil / 25000:.3f}":
                return self.condition.oil
            scaled = round(value, 3) * 25000
            if not isfinite(scaled):
                raise ValueError(tr("common.invalid_number"))
            return round(scaled)
        return value

    def validate(self):
        values = {}
        for line_edit, read in self.line_edits:
            try:
                values[line_edit.config_key] = read()
            except ValueError as error:
                if not self.advanced:
                    self.warningLabel.setText(f"{line_edit.label_box.text()}: {error}")
                    self.warningLabel.show()
                line_edit.setFocus()
                line_edit.selectAll()
                return False

        for key, value in values.items():
            setattr(self.condition, key, value)
        cfg.save()
        self.context.edited = any(value != 0 for value in values.values())
        return True
