from PySide6.QtWidgets import QFormLayout, QHBoxLayout
from qfluentwidgets import BodyLabel, CaptionLabel, ComboBox, MessageBoxBase, PushButton, SpinBox, TitleLabel, setFont

from config import cfg
from config.cfg_dict_tying import FogTarget
from language import tr


class FogTargetDialog(MessageBoxBase):
    modes = ("any", "eq", "ge", "le")

    def __init__(self, parent, target: FogTarget, star: bool):
        super().__init__(parent)
        self.yesButton.setText(tr("common.confirm"))
        self.cancelButton.setText(tr("common.cancel"))
        self.viewLayout.addWidget(TitleLabel(tr("search.fog.hives" if star else "search.fog.bases")))
        note = CaptionLabel(tr("search.fog.hive_tip" if star else "search.fog.base_tip"))
        note.setWordWrap(True)
        self.viewLayout.addWidget(note)
        layout = QFormLayout()
        row = QHBoxLayout()
        self.mode = ComboBox()
        self.mode.addItems([tr(f"search.fog.{key}") for key in self.modes])
        self.mode.setCurrentIndex(self.modes.index(target.mode))
        self.count = SpinBox()
        self.count.setRange(0, 65535)
        self.count.setValue(target.count)
        self.count.setEnabled(target.mode != "any")
        self.mode.currentIndexChanged.connect(lambda index: self.count.setEnabled(index != 0))
        row.addWidget(self.mode)
        row.addWidget(self.count)
        layout.addRow(BodyLabel(tr("search.fog.hive_short" if star else "search.fog.base_short")), row)
        self.viewLayout.addLayout(layout)
        self.widget.setMinimumWidth(min(400, parent.width()))

    def selection(self) -> FogTarget:
        return FogTarget(mode=self.modes[self.mode.currentIndex()], count=self.count.value())


class FogTargetButton(PushButton):
    def __init__(self, condition, star: bool):
        super().__init__()
        setFont(self, 12)
        self.condition = condition
        self.star = star
        self.clicked.connect(self.edit_target)
        self.refresh()

    def refresh(self):
        target = self.condition.fog
        label = tr("search.fog.hive_short" if self.star else "search.fog.base_short")
        comparison = {"any": "", "eq": "=", "ge": "≥", "le": "≤"}[target.mode]
        summary = f"{comparison}{target.count}" if comparison else tr("search.fog.any")
        self.setText(f"{label} {summary}" if comparison else label)
        self.setToolTip(f"{label}: {summary}")

    def edit_target(self):
        dialog = FogTargetDialog(self.window(), self.condition.fog, self.star)
        try:
            if dialog.exec():
                self.condition.fog = dialog.selection()
                cfg.save()
                self.refresh()
        finally:
            dialog.deleteLater()
