import os
from time import sleep

from PySide6.QtCore import QSignalBlocker, QThread, Qt, Signal
from PySide6.QtGui import QColor
from PySide6.QtWidgets import QApplication, QFileDialog, QFrame, QGridLayout, QHBoxLayout, QVBoxLayout, QWidget
from qfluentwidgets import (
    BodyLabel,
    CaptionLabel,
    MaskDialogBase,
    PrimaryPushButton,
    ProgressBar,
    PushButton,
    ScrollArea,
    TitleLabel,
    isDarkTheme,
)

from CApi import GetDataManager, SeedStruct
from config import cfg
from GUI.Compoents import ConfigCheckBox
from language import tr
from logger import log

from ..Compoents.combox import ResourceRateComboBox
from ...Compoents.dark_fog_dialog import DarkFogMessageBox
from .formatter import save_seed_info


class ExportThread(QThread):
    progress = Signal(int)

    def __init__(self, parent, selected_seeds, resource_index, dark_fog_settings, dir_path, csv_config, max_thread):
        super().__init__(parent)
        self.selected_seeds = selected_seeds
        self.resource_index = resource_index
        self.dark_fog_settings = dark_fog_settings
        self.dir_path = dir_path
        self.csv_config = csv_config
        self.max_thread = max_thread
        self.completed = False

    def run(self):
        try:
            self._export()
        except Exception as e:
            log.error(f"Error occurred while exporting seeds: {e}")

    def _export(self):
        total = len(self.selected_seeds)
        max_thread = max(1, min(self.max_thread, total, 128))
        manager = GetDataManager(max_thread, False, min(32, max_thread))
        submitted = received = 0
        try:
            while received < total:
                if self.isInterruptionRequested():
                    return
                while submitted < min(received + max_thread, total):
                    seed_id, star_num = self.selected_seeds[submitted]
                    manager.add_task(SeedStruct(seed_id, star_num, self.resource_index, *self.dark_fog_settings))
                    submitted += 1

                results = manager.get_results()
                if not results:
                    sleep(0.02)
                    continue
                received += len(results)
                for result in results:
                    if self.isInterruptionRequested():
                        return
                    file_path = os.path.join(self.dir_path, f"{result.seed_id}_{result.star_num}.csv")
                    save_seed_info(file_path, result, self.csv_config)
                self.progress.emit(received)
            self.completed = True
        finally:
            # 原生 shutdown 等待任务时会持有 GIL，先等已提交的任务自然完成。
            while received < submitted:
                results = manager.get_results()
                received += len(results)
                if not results:
                    sleep(0.02)
            manager.shutdown()


class ChoiceWindow(QFrame):
    def __init__(self, resource_index, parent=None):
        super().__init__(parent)
        layout = QVBoxLayout(self)
        layout.setContentsMargins(15, 15, 15, 15)
        layout.setSpacing(8)
        background = "#2b2b2b" if isDarkTheme() else "#ffffff"
        border = "#505050" if isDarkTheme() else "#c8c8c8"
        self.setObjectName("exportChoices")
        self.setStyleSheet(f"#exportChoices {{ background-color: {background}; border-radius: 8px; }}")

        title = QHBoxLayout()
        title.addWidget(TitleLabel(tr("viewer.export.title")))
        title.addStretch()
        title.addWidget(BodyLabel(tr("viewer.export.resource_rate")))
        self.resource_rate_combox = ResourceRateComboBox()
        self.resource_rate_combox.setCurrentIndex(resource_index)
        title.addWidget(self.resource_rate_combox)
        self.dark_fog_button = PushButton(tr("viewer.dark_fog.button"))
        title.addWidget(self.dark_fog_button)
        layout.addLayout(title)

        actions = QHBoxLayout()
        self.select_all_button = PushButton(tr("viewer.export.select_all"))
        self.select_all_button.clicked.connect(self._select_all)
        actions.addWidget(self.select_all_button)
        actions.addStretch()
        layout.addLayout(actions)

        self.sections = ScrollArea(self)
        self.sections.setWidgetResizable(True)
        self.sections.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
        self.sections.setStyleSheet("QScrollArea { background: transparent; border: none; }")
        page = QWidget()
        page.setStyleSheet("background: transparent;")
        section_layout = QVBoxLayout(page)
        section_layout.setContentsMargins(0, 0, 10, 0)
        self.checkboxes = []
        self.table_checkboxes = []
        for section in ("galaxy", "star", "planet"):
            section_config = getattr(cfg.config.csv, section)
            frame = QFrame()
            frame.setObjectName("exportSection")
            frame.setStyleSheet(f"#exportSection {{ border: 1px solid {border}; border-radius: 8px; }}")
            frame_layout = QVBoxLayout(frame)
            header = QHBoxLayout()
            header.addWidget(BodyLabel(tr(f"viewer.export.{section}_section")))
            header.addStretch()
            table_box = ConfigCheckBox(
                tr(f"viewer.export.create_{section}_table"), config_obj=section_config, config_key="enable",
            )
            self.checkboxes.append(table_box)
            self.table_checkboxes.append(table_box)
            header.addWidget(table_box)
            frame_layout.addLayout(header)

            fields = QWidget()
            grid = QGridLayout(fields)
            grid.setContentsMargins(0, 0, 0, 0)
            keys = [key for key in type(section_config).model_fields if key != "enable"]
            for index, key in enumerate(keys):
                box = ConfigCheckBox(tr(f"viewer.export.fields.{key}"), config_obj=section_config, config_key=key)
                self.checkboxes.append(box)
                grid.addWidget(box, index // 3, index % 3)
            fields.setEnabled(table_box.isChecked())
            table_box.toggled.connect(fields.setEnabled)
            table_box.toggled.connect(self.update_export_button)
            frame_layout.addWidget(fields)
            section_layout.addWidget(frame)
        section_layout.addStretch()
        self.sections.setWidget(page)
        layout.addWidget(self.sections, 1)

        self.progress_text = CaptionLabel("")
        self.progressBar = ProgressBar()
        self.progressBar.setValue(0)
        self.progressBar.setFixedHeight(9)
        layout.addWidget(self.progress_text)
        layout.addWidget(self.progressBar)

        buttons = QHBoxLayout()
        self.yesButton = PrimaryPushButton(tr("viewer.export.export"))
        self.cancelButton = PushButton(tr("common.cancel"))
        buttons.addWidget(self.yesButton)
        buttons.addWidget(self.cancelButton)
        layout.addLayout(buttons)
        self.update_export_button()

    def _select_all(self):
        for box in self.checkboxes:
            if box in self.table_checkboxes:
                box.setChecked(True)
            else:
                with QSignalBlocker(box):
                    box.setChecked(True)
                setattr(box.config_obj, box.config_key, True)
        cfg.save()

    def update_export_button(self):
        self.yesButton.setEnabled(
            self.sections.isEnabled() and any(box.isChecked() for box in self.table_checkboxes)
        )

    def set_exporting(self, exporting):
        self.sections.setEnabled(not exporting)
        self.select_all_button.setEnabled(not exporting)
        self.resource_rate_combox.setEnabled(not exporting)
        self.dark_fog_button.setEnabled(not exporting)
        self.update_export_button()


class ExportWindow(MaskDialogBase):
    def __init__(self, parent, selected_seeds, resource_index, dark_fog_settings):
        super().__init__(parent)
        self.selected_seeds = selected_seeds
        self.dark_fog_settings = dark_fog_settings
        self.worker = None
        self.cancelling = False
        self.setModal(True)
        self.setShadowEffect(60, (0, 10), QColor(0, 0, 0, 50))
        self.setMaskColor(QColor(0, 0, 0, 110))
        layout = QHBoxLayout(self.widget)
        layout.setContentsMargins(25, 25, 25, 25)
        self.widget.setMinimumWidth(600)
        self.widget.setMaximumWidth(760)
        self.widget.setMaximumHeight(720)

        self.left_dialog = ChoiceWindow(resource_index, self.widget)
        layout.addWidget(self.left_dialog)
        self.left_dialog.dark_fog_button.clicked.connect(self._edit_dark_fog)
        self.left_dialog.yesButton.clicked.connect(self._start_export)
        self.left_dialog.cancelButton.clicked.connect(self.reject)
        QApplication.instance().aboutToQuit.connect(self._stop_on_exit)

    def _edit_dark_fog(self):
        dialog = DarkFogMessageBox(self.dark_fog_settings, self)
        if dialog.exec() == dialog.DialogCode.Accepted:
            self.dark_fog_settings = dialog.selected_settings()
        dialog.deleteLater()

    def _start_export(self):
        dir_path = QFileDialog.getExistingDirectory(self, tr("viewer.export.select_folder"))
        if not dir_path:
            return

        self.left_dialog.set_exporting(True)
        self.left_dialog.progress_text.setText(tr("viewer.export.generating_tasks"))
        self.left_dialog.progressBar.setMaximum(len(self.selected_seeds))
        self.left_dialog.progressBar.setValue(0)
        self.worker = ExportThread(
            self, self.selected_seeds, self.left_dialog.resource_rate_combox.current_resource_index(),
            self.dark_fog_settings, dir_path, cfg.config.csv.model_copy(deep=True), cfg.config.max_thread,
        )
        self.worker.progress.connect(self._update_progress)
        self.worker.finished.connect(self._finish_export)
        self.worker.start()

    def _update_progress(self, finished):
        if not self.cancelling:
            total = len(self.selected_seeds)
            self.left_dialog.progress_text.setText(f"{finished}/{total}({finished/total:.0%})")
            self.left_dialog.progressBar.setValue(finished)

    def _finish_export(self):
        completed = self.worker.completed
        self.worker.deleteLater()
        self.worker = None
        if self.cancelling:
            super().reject()
        elif completed:
            self.accept()
        else:
            self.left_dialog.progress_text.setText(tr("viewer.export.failed"))
            self.left_dialog.set_exporting(False)

    def reject(self):
        if self.worker is None:
            super().reject()
            return
        self.cancelling = True
        self.worker.requestInterruption()
        self.left_dialog.progress_text.setText(tr("viewer.export.cancelling_tasks"))
        self.left_dialog.cancelButton.setEnabled(False)

    def _stop_on_exit(self):
        if self.worker is not None:
            self.worker.requestInterruption()
            self.worker.wait()

    def _onDone(self, code):
        super()._onDone(code)
        self.deleteLater()
