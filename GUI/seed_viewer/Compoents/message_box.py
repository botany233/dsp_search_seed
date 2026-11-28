from PySide6.QtWidgets import QFormLayout
from qfluentwidgets import BodyLabel, ComboBox, TitleLabel, CaptionLabel, LineEdit, MessageBoxBase, SegmentedWidget
from CApi.const_values import (
    dark_fog_initial_colonize_rates_c, dark_fog_max_density_rates_c,
    dark_fog_initial_growth_rates_c, dark_fog_growth_speed_factors_c,
)
from language import tr

from ..seed_list import SeedList

DARK_FOG_FIELDS = (
    ("viewer.dark_fog.initial_colonize", dark_fog_initial_colonize_rates_c),
    ("viewer.dark_fog.max_density", dark_fog_max_density_rates_c),
    ("viewer.dark_fog.initial_growth", dark_fog_initial_growth_rates_c),
    ("viewer.dark_fog.growth_speed", dark_fog_growth_speed_factors_c),
)


class DarkFogMessageBox(MessageBoxBase):
    def __init__(self, settings: tuple[bool, int, int, int, int], parent=None):
        super().__init__(parent)
        self.yesButton.setText(tr("viewer.dark_fog.apply"))
        self.cancelButton.setText(tr("common.cancel"))
        self.viewLayout.addWidget(TitleLabel(tr("viewer.dark_fog.title"), self))

        form = QFormLayout()
        self.viewLayout.addLayout(form)
        self.mode_segment = SegmentedWidget(self)
        for mode in ("peace", "combat"):
            self.mode_segment.addItem(mode, tr(f"viewer.dark_fog.{mode}"))
        self.mode_segment.setCurrentItem("combat" if settings[0] else "peace")
        form.addRow(BodyLabel(tr("viewer.dark_fog.mode")), self.mode_segment)

        self.rate_combos = []
        for (label, rates), index in zip(DARK_FOG_FIELDS, settings[1:]):
            combo = ComboBox(self)
            combo.addItems([f"{rate}%" for rate in rates])
            combo.setCurrentIndex(index)
            form.addRow(BodyLabel(tr(label)), combo)
            self.rate_combos.append(combo)

        self.mode_segment.currentItemChanged.connect(self._update_rates_enabled)
        self._update_rates_enabled(self.mode_segment.currentRouteKey())
        self.widget.setMinimumWidth(340)

    def _update_rates_enabled(self, mode: str) -> None:
        for combo in self.rate_combos:
            combo.setEnabled(mode == "combat")

    def selected_settings(self) -> tuple[bool, int, int, int, int]:
        colonize, density, growth, speed = self.rate_combos
        return (self.mode_segment.currentRouteKey() == "combat", colonize.currentIndex(),
                density.currentIndex(), growth.currentIndex(), speed.currentIndex())


class ManualAddMessageBox(MessageBoxBase):
    def __init__(self, seed_list: SeedList, parent=None):
        super().__init__(parent)
        self.yesButton.setText(tr("common.confirm"))
        self.cancelButton.setText(tr("common.cancel"))

        title_label = TitleLabel(tr("viewer.manual_add.title"), self)
        self.viewLayout.addWidget(title_label)

        self.seed_id = LineEdit(self)
        self.seed_id.setPlaceholderText(tr("viewer.manual_add.seed_id"))
        self.viewLayout.addWidget(self.seed_id)
        self.star_num = LineEdit(self)
        self.star_num.setPlaceholderText(tr("viewer.manual_add.star_num"))
        self.viewLayout.addWidget(self.star_num)

        self.warning_label = CaptionLabel(self)
        self.viewLayout.addWidget(self.warning_label)
        self.buttonGroup.setMinimumWidth(370)

        self.seed_list = seed_list

    def validate(self):
        try:
            seed = int(self.seed_id.text())
            star_num = int(self.star_num.text())
        except Exception:
            self.warning_label.setText(tr("viewer.manual_add.invalid_seed"))
            return False
        else:
            if not (0 <= seed <= 99999999 and 32 <= star_num <= 64):
                self.warning_label.setText(tr("viewer.manual_add.invalid_seed"))
                return False
            elif self.seed_list.is_exist(seed, star_num):
                self.warning_label.setText(tr("viewer.manual_add.seed_exists"))
                return False
            else:
                return True
