from PySide6.QtWidgets import QFormLayout
from qfluentwidgets import BodyLabel, ComboBox, TitleLabel, MessageBoxBase, SegmentedWidget
from CApi.const_values import (
    dark_fog_initial_colonize_rates_c, dark_fog_max_density_rates_c,
    dark_fog_initial_growth_rates_c, dark_fog_growth_speed_factors_c,
)
from language import tr


DARK_FOG_FIELDS = (
    ("viewer.dark_fog.initial_colonize", dark_fog_initial_colonize_rates_c),
    ("viewer.dark_fog.max_density", dark_fog_max_density_rates_c),
    ("viewer.dark_fog.initial_growth", dark_fog_initial_growth_rates_c),
    ("viewer.dark_fog.growth_speed", dark_fog_growth_speed_factors_c),
)


class DarkFogForm(QFormLayout):
    def __init__(self, settings: tuple[bool, int, int, int, int]):
        super().__init__()
        self.mode_segment = SegmentedWidget()
        for mode in ("peace", "combat"):
            self.mode_segment.addItem(mode, tr(f"viewer.dark_fog.{mode}"))
        self.mode_segment.setCurrentItem("combat" if settings[0] else "peace")
        self.addRow(BodyLabel(tr("viewer.dark_fog.mode")), self.mode_segment)

        self.rate_combos = []
        for (label, rates), index in zip(DARK_FOG_FIELDS, settings[1:]):
            combo = ComboBox()
            combo.addItems([f"{rate}%" for rate in rates])
            combo.setCurrentIndex(index)
            self.addRow(BodyLabel(tr(label)), combo)
            self.rate_combos.append(combo)

        self.mode_segment.currentItemChanged.connect(self._update_rates_enabled)
        self._update_rates_enabled(self.mode_segment.currentRouteKey())

    def _update_rates_enabled(self, mode: str) -> None:
        for combo in self.rate_combos:
            combo.setEnabled(mode == "combat")

    def selected_settings(self) -> tuple[bool, int, int, int, int]:
        colonize, density, growth, speed = self.rate_combos
        return (self.mode_segment.currentRouteKey() == "combat", colonize.currentIndex(),
                density.currentIndex(), growth.currentIndex(), speed.currentIndex())


class DarkFogMessageBox(MessageBoxBase):
    def __init__(self, settings: tuple[bool, int, int, int, int], parent=None):
        super().__init__(parent)
        self.yesButton.setText(tr("viewer.dark_fog.apply"))
        self.cancelButton.setText(tr("common.cancel"))
        self.viewLayout.addWidget(TitleLabel(tr("viewer.dark_fog.title"), self))
        self.form = DarkFogForm(settings)
        self.viewLayout.addLayout(self.form)
        self.widget.setMinimumWidth(340)

    def selected_settings(self) -> tuple[bool, int, int, int, int]:
        return self.form.selected_settings()
