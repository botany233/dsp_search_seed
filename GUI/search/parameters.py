from PySide6.QtCore import QLocale, Qt
from PySide6.QtGui import QIntValidator
from PySide6.QtWidgets import QAbstractScrollArea, QFormLayout, QFrame, QHBoxLayout, QVBoxLayout, QWidget
from qfluentwidgets import BodyLabel, CaptionLabel, ComboBox, LineEdit, MessageBoxBase, ScrollArea, StrongBodyLabel, TitleLabel

from CApi import resource_rate_c
from config.cfg_dict_tying import SharedSearchConfig
from language import tr, tr_domain

from ..Compoents.dark_fog_dialog import DARK_FOG_FIELDS, DarkFogForm


class SearchParametersDialog(MessageBoxBase):
    def __init__(self, settings: SharedSearchConfig, parent=None):
        super().__init__(parent)
        self.yesButton.setText(tr("viewer.dark_fog.apply"))
        self.cancelButton.setText(tr("common.cancel"))
        self.viewLayout.addWidget(TitleLabel(tr("search.main.parameters"), self))

        self.form_scroll = ScrollArea(self.widget)
        self.form_scroll.setFrameShape(QFrame.Shape.NoFrame)
        self.form_scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
        self.form_scroll.setWidgetResizable(True)
        self.form_scroll.setSizeAdjustPolicy(QAbstractScrollArea.SizeAdjustPolicy.AdjustToContents)
        panel = QWidget()
        panel.setStyleSheet("background: transparent")
        panel_layout = QVBoxLayout(panel)
        panel_layout.setContentsMargins(0, 0, 0, 0)

        form = QFormLayout()
        panel_layout.addLayout(form)
        self.range_inputs = {}
        if settings.search_mode == 0:
            self._add_range(form, "seed_range", "start_seed", "end_seed", 0, 99999999, settings)
            self._add_range(form, "star_count", "start_star_num", "end_star_num", 32, 64, settings)

        self.resource_rate = ComboBox()
        for value in resource_rate_c:
            self.resource_rate.addItem(tr_domain("resource_rates", value), userData=value)
        if settings.resource_rate in resource_rate_c:
            self.resource_rate.setCurrentIndex(resource_rate_c.index(settings.resource_rate))
        form.addRow(BodyLabel(tr("search.main.resource_rate")), self.resource_rate)

        self.warning = CaptionLabel()
        self.warning.setWordWrap(True)
        self.warning.hide()
        panel_layout.addWidget(self.warning)
        panel_layout.addWidget(StrongBodyLabel(tr("viewer.dark_fog.title")))
        self.dark_fog = DarkFogForm(settings.dark_fog_settings)
        panel_layout.addLayout(self.dark_fog)
        panel_layout.addStretch()
        self.form_scroll.setWidget(panel)
        self.form_scroll.setStyleSheet("background: transparent")
        self.viewLayout.addWidget(self.form_scroll)
        self.widget.setMinimumWidth(440)

    def _add_range(self, form, label_key, start_key, end_key, minimum, maximum, settings):
        row = QHBoxLayout()
        number_locale = QLocale.c()
        number_locale.setNumberOptions(QLocale.NumberOption.RejectGroupSeparator)
        for key in (start_key, end_key):
            if key == end_key:
                row.addWidget(BodyLabel(tr("search.main.to")))
            editor = LineEdit()
            validator = QIntValidator(minimum, maximum, editor)
            validator.setLocale(number_locale)
            editor.setValidator(validator)
            editor.setText(str(getattr(settings, key)))
            row.addWidget(editor, 1)
            self.range_inputs[key] = editor
        form.addRow(BodyLabel(tr(f"search.main.{label_key}")), row)

    def validate(self) -> bool:
        for editor in self.range_inputs.values():
            validator = editor.validator()
            value, is_int = validator.locale().toInt(editor.text())
            if not is_int:
                return self._show_warning(editor, tr("common.invalid_number"))
            if value < validator.bottom():
                return self._show_warning(editor, tr("common.min_value").format(value=validator.bottom()))
            if value > validator.top():
                return self._show_warning(editor, tr("common.max_value").format(value=validator.top()))
        for start_key, end_key in (("start_seed", "end_seed"), ("start_star_num", "end_star_num")):
            if start_key in self.range_inputs:
                start = self.range_inputs[start_key]
                end = self.range_inputs[end_key]
                if int(start.text()) > int(end.text()):
                    return self._show_warning(end, tr("search.main.invalid_range"))
        return True

    def _show_warning(self, editor: LineEdit, message: str) -> bool:
        self.warning.setText(message)
        self.warning.show()
        editor.setFocus()
        editor.selectAll()
        self.form_scroll.ensureWidgetVisible(self.warning)
        return False

    def selected_values(self) -> dict:
        return {
            **{key: int(editor.text()) for key, editor in self.range_inputs.items()},
            "resource_rate": self.resource_rate.currentData(),
            "dark_fog_settings": self.dark_fog.selected_settings(),
        }


def search_parameters_summary(settings: SharedSearchConfig, imported_seed_count: int) -> str:
    parts = []
    if settings.search_mode == 0:
        parts.extend((
            f'{tr("search.main.seed_range")} {settings.start_seed}–{settings.end_seed}',
            f'{tr("search.main.star_count")} {settings.start_star_num}–{settings.end_star_num}',
        ))
    else:
        parts.append(tr("search.status.seed_count").format(count=imported_seed_count))
    parts.append(f'{tr("search.main.resource_rate")} {tr_domain("resource_rates", settings.resource_rate)}')
    combat, *indices = settings.dark_fog_settings
    if combat:
        rates = [values[index] for (_, values), index in zip(DARK_FOG_FIELDS, indices)]
        fog = tr("search.main.fog_combat_summary").format(
            colonize=rates[0], density=rates[1], growth=rates[2], speed=rates[3],
        )
    else:
        fog = tr("viewer.dark_fog.peace")
    parts.append(tr("search.main.fog_summary").format(settings=fog))
    return "  ·  ".join(parts)
