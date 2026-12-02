from PySide6.QtCore import QObject, Qt, Signal
from PySide6.QtWidgets import QDialog, QFormLayout, QHBoxLayout, QVBoxLayout, QWidget
from qfluentwidgets import BodyLabel, CaptionLabel, ComboBox, MessageBoxBase, PushButton, ScrollArea, SegmentedWidget, TitleLabel

from config import cfg
from config.dark_fog import DARK_FOG_VALUES, DarkFogSettings
from language import tr


class _DarkFogSignals(QObject):
    changed = Signal()


dark_fog_signals = _DarkFogSignals()
_AGGRESSION = ("dummy", "passive", "torpid", "normal", "sharp", "rampage")


def _text(key):
    return tr(f"viewer.dark_fog.{key}")


def _value_text(field, value):
    if field == "aggressiveness":
        return _text(f"aggression.{_AGGRESSION[DARK_FOG_VALUES[field].index(value)]}")
    if field == "initial_level":
        return str(int(value))
    if field == "max_density":
        return f"{value:g}x"
    return f"{value:.0%}"


def _difficulty_text(settings):
    difficulty = settings.difficulty
    # The game rounds its four-decimal coefficient up on a half step (e.g. 2.2865 -> 2.287).
    ten_thousandths = round(difficulty * 10000)
    value = f"{difficulty:.2f}" if ten_thousandths >= 99999 else f"{(ten_thousandths + 5) // 10 / 1000:.3f}"
    return _text("difficulty").format(value=value)


def dark_fog_summary(settings):
    if not settings.is_combat_mode:
        return _text("peace")
    aggression = _value_text("aggressiveness", settings.aggressiveness)
    return f"{_text('combat')} · {aggression}\n{_difficulty_text(settings)}"


class DarkFogMessageBox(MessageBoxBase):
    """Edit a draft. Closing the dialog never touches the live configuration."""

    def __init__(self, settings: DarkFogSettings, parent):
        super().__init__(parent)
        self.yesButton.setText(_text("apply"))
        self.cancelButton.setText(tr("common.cancel"))
        self.viewLayout.setSpacing(8)
        self.viewLayout.setContentsMargins(24, 18, 24, 18)
        self.viewLayout.addWidget(TitleLabel(_text("title"), self))
        self.viewLayout.addWidget(CaptionLabel(_text("shared"), self))

        self.mode_segment = SegmentedWidget(self)
        for mode in ("peace", "combat"):
            self.mode_segment.addItem(mode, _text(mode))
        self.viewLayout.addWidget(self.mode_segment)

        scroll = ScrollArea(self)
        scroll.setWidgetResizable(True)
        scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        scroll.setStyleSheet("QScrollArea { background: transparent; border: none; }")
        page = QWidget()
        page.setObjectName("darkFogPage")
        page.setStyleSheet("#darkFogPage { background: transparent; }")
        page_layout = QVBoxLayout(page)
        page_layout.setContentsMargins(0, 4, 12, 4)
        form = QFormLayout()
        form.setFieldGrowthPolicy(QFormLayout.AllNonFixedFieldsGrow)
        form.setVerticalSpacing(4)
        page_layout.addLayout(form)
        self.combos = {}
        for field, values in DARK_FOG_VALUES.items():
            combo = ComboBox(page)
            combo.addItems([_value_text(field, value) for value in values])
            self.combos[field] = combo
            label = BodyLabel(_text(field), page)
            label.setBuddy(combo)
            combo.setAccessibleName(label.text())
            if field in ("aggressiveness", "initial_colonize", "initial_growth"):
                tip = _text(f"{field}_hint")
                label.setToolTip(tip)
                combo.setToolTip(tip)
            form.addRow(label, combo)
        page_layout.addStretch()
        scroll.setWidget(page)
        # Leave the mode switch and action buttons visible on smaller windows.
        scroll.setMinimumHeight(64)
        scroll.setMaximumHeight(page.sizeHint().height())
        self.viewLayout.addWidget(scroll, 1)

        self.hint = CaptionLabel(self)
        self.hint.setWordWrap(True)
        self.viewLayout.addWidget(self.hint)
        footer = QHBoxLayout()
        self.difficulty_label = BodyLabel(self)
        footer.addWidget(self.difficulty_label)
        footer.addStretch()
        self.reset_button = PushButton(_text("reset"), self)
        self.reset_button.clicked.connect(lambda: self._load(DarkFogSettings()))
        footer.addWidget(self.reset_button)
        self.viewLayout.addLayout(footer)
        self.widget.setMinimumWidth(420)
        self._load(settings)
        for combo in self.combos.values():
            combo.currentIndexChanged.connect(self._refresh)
        self.mode_segment.currentItemChanged.connect(self._refresh)

    def _load(self, settings):
        self.mode_segment.setCurrentItem("combat" if settings.is_combat_mode else "peace")
        for field, combo in self.combos.items():
            combo.setCurrentIndex(DARK_FOG_VALUES[field].index(getattr(settings, field)))
        self._refresh()

    def _refresh(self):
        settings = self.selected_settings()
        for combo in self.combos.values():
            combo.setEnabled(settings.is_combat_mode)
        self.reset_button.setEnabled(settings.is_combat_mode)
        self.difficulty_label.setText(_difficulty_text(settings))
        self.hint.setText(_text("count_hint" if settings.is_combat_mode else "peace_hint"))

    def selected_settings(self) -> DarkFogSettings:
        return DarkFogSettings(is_combat_mode=self.mode_segment.currentRouteKey() == "combat", **{
            field: DARK_FOG_VALUES[field][combo.currentIndex()] for field, combo in self.combos.items()
        })


def edit_dark_fog(parent):
    dialog = DarkFogMessageBox(cfg.config.dark_fog, parent if isinstance(parent, QDialog) else parent.window())
    if dialog.exec() == QDialog.Accepted:
        selected = dialog.selected_settings()
        if selected != cfg.config.dark_fog:
            cfg.config.dark_fog = selected
            cfg.save()
            dark_fog_signals.changed.emit()
    dialog.deleteLater()
