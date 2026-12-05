from csv import reader

from PySide6.QtWidgets import QFrame, QHBoxLayout, QVBoxLayout, QWidget, QFileDialog, QGridLayout, QTreeWidgetItem, QApplication, QDialog, QSizePolicy
from PySide6.QtCore import Qt, QTimer
from qfluentwidgets import BodyLabel, CaptionLabel, PushButton

from CApi import GalaxyData, GetDataQueue, SeedStruct
from config import cfg
# from logger import log
from language import tr
from .Compoents import (
    ResourceRateComboBox, SeedScroll, SeedText, AstroTree, AstroInfo,
    MainTypeComboBox, SubTypeComboBox, SortOrderSwitch, QuickSortSwitch,
    ManualAddMessageBox,
)
from .sort_seed import SortThread
from .seed_list import SeedList
from .export.dialog import ExportWindow
from ..Compoents.dark_fog_dialog import DARK_FOG_FIELDS, DarkFogMessageBox

class ViewerInterface(QFrame):
    def __init__(self, parent=None):
        super().__init__(parent)
        self.seed_list = SeedList(100000)
        self.seed_buffer = {}
        self.max_buffer = 100

        self.current_select = None
        self.dark_fog_settings = (False, 4, 0, 4, 2)
        # 原生队列按提交顺序返回，结果本身没有黑雾档位。
        self.pending_seeds = {}
        self.get_data_manager = GetDataQueue(32)
        self.result_timer = QTimer(self)
        self.result_timer.setInterval(20)
        self.result_timer.timeout.connect(self.__collect_seed_results)

        self.mainLayout = QHBoxLayout(self)
        self.__init_left()
        self.__init_middle()
        self.__init_right()
        self.mainLayout.setStretch(0, 1)
        self.mainLayout.setStretch(1, 2)
        self.mainLayout.setStretch(2, 1)
        self.resource_rate_combo.currentIndexChanged.connect(self.__on_select_seed_change)

        self.sort_thread = SortThread(self)
        self.sort_thread.label_text.connect(self.progress_label.setText)
        self.sort_thread.started.connect(self.__on_sort_started)
        self.sort_thread.completed.connect(self.__on_sort_completed)
        self.sort_thread.finished.connect(self.__on_sort_finished)

    def __init_left(self):
        self.leftWidget = QWidget()
        self.leftWidget.setFixedWidth(263)
        self.mainLayout.addWidget(self.leftWidget)
        self.leftLayout = QVBoxLayout(self.leftWidget)

        self.leftLayout.setContentsMargins(0, 0, 0, 0)

        resource_rate_layout = QHBoxLayout()
        resource_rate_layout.setSpacing(4)
        resource_rate_layout.addWidget(BodyLabel(tr("viewer.main.resource_rate")))
        self.resource_rate_combo = ResourceRateComboBox(compact=True)
        resource_rate_layout.addWidget(self.resource_rate_combo, 1)
        self.dark_fog_button = PushButton(tr("viewer.dark_fog.button"))
        self.dark_fog_button.clicked.connect(self.__edit_dark_fog)
        resource_rate_layout.addWidget(self.dark_fog_button)
        self.leftLayout.addLayout(resource_rate_layout)

        self.dark_fog_summary = CaptionLabel()
        self.dark_fog_summary.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        metrics = self.dark_fog_summary.fontMetrics()
        self.dark_fog_summary.setFixedHeight(metrics.height() + metrics.lineSpacing())
        self.dark_fog_summary.setAlignment(Qt.AlignLeft | Qt.AlignTop)
        self.leftLayout.addWidget(self.dark_fog_summary)
        self.__update_dark_fog_summary()

        self.seed_scroll = SeedScroll(self.seed_list)
        self.leftLayout.addWidget(self.seed_scroll)
        self.seed_scroll.itemClicked.connect(self.__on_select_seed_change)
        self.seed_scroll.export_requested.connect(self.__export_selected_seed_info)

        self.seed_text = SeedText(self.seed_list)
        self.seed_scroll.SeedListUpdated.connect(self.seed_text.fresh)
        self.seed_text.setAlignment(Qt.AlignBottom)
        self.leftLayout.addWidget(self.seed_text)

        self.seed_table_button_layout = QHBoxLayout()

        self.delete_button = PushButton(tr("viewer.main.delete_selected"))
        self.delete_button.setFixedHeight(30)
        self.delete_button.clicked.connect(self.__on_delete_button_clicked)
        self.seed_table_button_layout.addWidget(self.delete_button)

        self.manual_add_button = PushButton(tr("viewer.main.manual_add"))
        self.manual_add_button.setFixedHeight(30)
        self.manual_add_button.clicked.connect(self.__on_manual_add_button_clicked)
        self.seed_table_button_layout.addWidget(self.manual_add_button)

        self.leftLayout.addLayout(self.seed_table_button_layout)

        self.seed_button_layout = QHBoxLayout()

        self.add_button = PushButton(tr("viewer.main.import_seed"))
        self.add_button.setFixedHeight(30)
        self.add_button.clicked.connect(self.__on_add_button_clicked)
        self.seed_button_layout.addWidget(self.add_button)

        self.export_button = PushButton(tr("viewer.main.export_seed"))
        self.export_button.setFixedHeight(30)
        self.export_button.clicked.connect(self.__on_export_button_clicked)
        self.seed_button_layout.addWidget(self.export_button)

        self.leftLayout.addLayout(self.seed_button_layout)

        self.seed_text.fresh()

    def __init_middle(self):
        self.astro_tree = AstroTree()
        self.astro_tree.itemClicked.connect(self.__on_select_astro)
        self.mainLayout.addWidget(self.astro_tree)

    def __init_right(self):
        self.rightLayout = QVBoxLayout()
        self.mainLayout.addLayout(self.rightLayout)

        self.astro_info = AstroInfo()

        self.buttonsLayout = QGridLayout()

        self.main_type_combo = MainTypeComboBox()
        self.sub_type_combo = SubTypeComboBox(self.main_type_combo)

        self.sort_order_switch = SortOrderSwitch()
        self.quick_sort_switch = QuickSortSwitch()

        self.progress_label = BodyLabel(tr("viewer.progress.initial"))

        self.start_button = PushButton(tr("viewer.main.start_sort"))
        self.start_button.clicked.connect(self.__on_start_button_clicked)
        self.stop_button = PushButton(tr("viewer.main.stop_sort"))
        self.stop_button.clicked.connect(self.__on_stop_button_clicked)
        self.stop_button.setEnabled(False)

        self.rightLayout.addWidget(self.astro_info)
        self.rightLayout.addStretch()
        self.rightLayout.addLayout(self.buttonsLayout)

        self.buttonsLayout.addWidget(self.main_type_combo, 0, 0)
        self.buttonsLayout.addWidget(self.sub_type_combo, 0, 1)
        self.buttonsLayout.addWidget(self.sort_order_switch, 1, 0)
        self.buttonsLayout.addWidget(self.quick_sort_switch, 1, 1)
        self.buttonsLayout.addWidget(self.progress_label, 2, 1)
        self.buttonsLayout.addWidget(self.start_button, 3, 0)
        self.buttonsLayout.addWidget(self.stop_button, 3, 1)

    def __on_manual_add_button_clicked(self) -> None:
        dlg = ManualAddMessageBox(self.seed_list, self)
        if dlg.exec() != QDialog.Accepted:
            return

        seed_id, star_num = int(dlg.seed_id.text()), int(dlg.star_num.text())
        if self.seed_list.add_seed(seed_id, star_num):
            self.seed_scroll.add_row(seed_id, star_num)
            self.seed_text.fresh()

    def __on_start_button_clicked(self) -> None:
        if self.sort_thread.isRunning():
            return
        if self.seed_list.get_seed_num()[0] < 1:
            self.progress_label.setText(f"<font color='red'>{tr('viewer.progress.no_seed_for_sort')}</font>")
            return
        self.start_button.setEnabled(False)
        self.stop_button.setEnabled(True)
        self.delete_button.setEnabled(False)
        self.add_button.setEnabled(False)
        self.sort_thread.end_flag = False
        self.sort_thread.start()

    def __on_stop_button_clicked(self) -> None:
        self.sort_thread.terminate()

    def __on_sort_started(self) -> None:
        self.seed_scroll.disable_context_menu = True

    def __on_sort_finished(self) -> None:
        self.start_button.setEnabled(True)
        self.stop_button.setEnabled(False)
        self.delete_button.setEnabled(True)
        self.add_button.setEnabled(True)
        self.seed_scroll.disable_context_menu = False

    def __on_sort_completed(self) -> None:
        self.progress_label.setText(tr("viewer.progress.sorting"))
        self.seed_scroll.do_sort(self.sort_order_switch.isChecked())
        self.progress_label.setText(tr("viewer.progress.completed"))

    def __edit_dark_fog(self) -> None:
        dialog = DarkFogMessageBox(self.dark_fog_settings, self)
        if dialog.exec() == QDialog.Accepted:
            self.dark_fog_settings = dialog.selected_settings()
            self.__update_dark_fog_summary()
            self.__on_select_seed_change()
        dialog.deleteLater()

    def __update_dark_fog_summary(self) -> None:
        combat, *indices = self.dark_fog_settings
        if not combat:
            self.dark_fog_summary.setText(tr("viewer.dark_fog.peace"))
            return
        rates = [f"{tr(label)} {values[index]}%" for (label, values), index in zip(DARK_FOG_FIELDS, indices)]
        self.dark_fog_summary.setText("\n".join([" · ".join(rates[:2]), " · ".join(rates[2:])]))

    def __on_select_seed_change(self) -> None:
        select_seed = self.seed_scroll.get_select_seed()
        if len(select_seed) != 1:
            self.current_select = None
            self.astro_tree.fresh()
            self.astro_tree.wait_ring.stop()
            self.astro_info.fresh(None)
            return

        seed_id, star_num = select_seed[0]
        resource_index = self.resource_rate_combo.current_resource_index()
        key = (seed_id, star_num, resource_index, *self.dark_fog_settings)
        if self.current_select == key:
            return
        self.current_select = key

        if key in self.seed_buffer:
            self.__show_seed(self.seed_buffer[key])
            return

        self.astro_tree.wait_ring.start()
        self.astro_info.fresh(None)
        if key not in self.pending_seeds:
            self.get_data_manager.add_task(SeedStruct(*key), cfg.config.max_thread)
            self.pending_seeds[key] = None
            if not self.result_timer.isActive():
                self.result_timer.start()

    def __collect_seed_results(self) -> None:
        for result in self.get_data_manager.get_results():
            key = next(iter(self.pending_seeds))
            del self.pending_seeds[key]
            if len(self.seed_buffer) >= self.max_buffer:
                self.seed_buffer.pop(next(iter(self.seed_buffer)))
            self.seed_buffer[key] = result
            if self.current_select == key:
                self.__show_seed(result)
        if not self.pending_seeds:
            self.result_timer.stop()

    def __show_seed(self, galaxy_data: GalaxyData) -> None:
        item = self.astro_tree.fresh(galaxy_data)
        self.astro_tree.wait_ring.stop()
        self.astro_info.fresh(item)

    def __on_select_astro(self, item: QTreeWidgetItem, column: int) -> None:
        if self.current_select is not None and self.current_select not in self.pending_seeds:
            self.astro_info.fresh(item)

    def __on_delete_button_clicked(self) -> None:
        data = self.seed_scroll.get_select_seed(True)
        self.seed_list.del_seeds(data)
        self.seed_text.fresh()
        self.__on_select_seed_change()

    def __export_selected_seed_info(self, selected_seeds: list) -> None:
        window = ExportWindow(
            self, selected_seeds, self.resource_rate_combo.current_resource_index(), self.dark_fog_settings,
        )
        window.show()

    def __on_export_button_clicked(self) -> None:
        file_path, _ = QFileDialog.getSaveFileName(
            self,
            tr("viewer.main.save_file"),
            "export_seed",
            "CSV Files (*.csv);"
        )

        if not file_path:
            return

        table_value = self.seed_scroll.get_table_value()
        QApplication.processEvents()
        with open(file_path, "w", encoding="utf-8") as f:
            f.write(f"seed_id, star_num, value\n")
            f.writelines(f"{i[0]}, {i[1]}, {i[2]}\n" for i in table_value)

    def __on_add_button_clicked(self) -> None:
        file_paths, _ = QFileDialog.getOpenFileNames(
            self,
            tr("viewer.main.select_csv"),
            '',
            'CSV Files (*.csv);'
        )

        if not file_paths:
            return

        for file_path in file_paths:
            if self.seed_list.is_full():
                break
            with open(file_path, "r", encoding="utf-8-sig") as f:
                data = reader(f)
                for row in data:
                    if self.seed_list.is_full():
                        break
                    try:
                        seed = int(row[0])
                        star_num = int(row[1])
                    except Exception:
                        continue
                    if self.seed_list.add_seed(seed, star_num):
                        self.seed_scroll.add_row(seed, star_num)
        self.seed_text.fresh()
