from csv import reader
from pathlib import Path

from PySide6.QtCore import Qt
from PySide6.QtWidgets import QApplication, QDialog, QFrame, QHBoxLayout, QBoxLayout, QFileDialog, QSizePolicy
from qfluentwidgets import BodyLabel, CaptionLabel, MessageBox, PushButton, VBoxLayout, SegmentedWidget

from CApi import SeedManager, resource_rate_c
from config import cfg
from language import tr
from logger import log

from .worker import SearchThread
from .progress import UserLayout
from .parameters import SearchParametersDialog, search_parameters_summary
from ..Compoents import AutoFixedConfigComboBox
from ..Compoents.Widgets.line_edit import LimitLineEdit
from .conditions.editor import SortTreeWidget
from .conditions.advanced import AdvancedConditionEditor


class SearchTopBarLayout(QBoxLayout):
    def minimumSize(self):
        size = super().minimumSize()
        if self.count() and self.direction() == QBoxLayout.LeftToRight:
            # 允许窗口缩到两行布局的宽度，resizeEvent 才能触发换行。
            size.setWidth(max(self.itemAt(i).minimumSize().width() for i in range(self.count())))
        return size


class SearchInterface(QFrame):
    def __init__(self, parent=None):
        super().__init__(parent)
        self.setObjectName("searchLayout")
        self.searchLayout = VBoxLayout(self)
        self.seed_manager = SeedManager()
        self._importing_seeds = False
        self._task_active = False
        self.__build__()
        self.search_thread = SearchThread(self.seed_manager, self)
        self.search_thread.finished.connect(self._on_search_finish)
        self.__switch_search_mode(cfg.config.shared_search.search_mode)

    def get_search_task(self) -> SearchThread:
        """返回退出协调及运行状态检查所需的搜索任务。"""
        return self.search_thread

    def __init__layout__(self):
        self.topBarLayout = SearchTopBarLayout(QBoxLayout.LeftToRight)
        self.searchLayout.addLayout(self.topBarLayout)
        self.topLayout = QHBoxLayout()
        self.topBarLayout.addLayout(self.topLayout, 1)
        self.modeLayout = QHBoxLayout()
        self.modeLayout.addStretch()
        self.topBarLayout.addLayout(self.modeLayout)
        self.middleLayout = QHBoxLayout()
        self.searchLayout.addLayout(self.middleLayout, stretch=1)
        self.userLayout = UserLayout()
        self.searchLayout.addLayout(self.userLayout)
        self.buttonLayout = QHBoxLayout()
        self.searchLayout.addStretch()
        self.searchLayout.addLayout(self.buttonLayout)
        self.searchLayout.setContentsMargins(10, 10, 10, 10)

    def __init__widgets__(self):
        self.parameters_button = PushButton(tr("search.main.parameters"))
        self.parameters_button.clicked.connect(self._edit_search_parameters)
        self.parameters_summary = CaptionLabel()
        self.parameters_summary.setTextFormat(Qt.TextFormat.PlainText)
        self.parameters_summary.setWordWrap(True)
        self.add_file_button = PushButton(tr("search.main.import_seed"))
        self.add_file_button.clicked.connect(self.__on_add_file_button_clicked)
        self.del_file_button = PushButton(tr("search.main.clear_seed"))
        self.del_file_button.clicked.connect(self.__on_del_file_button_clicked)
        self.seed_count_label = BodyLabel()
        settings = cfg.config.shared_search
        self.range_widgets = []
        self.range_editors = []
        for label, key, minimum, maximum, end_default in (
            ("seed_range", "seed", 0, 99999999, 99999),
            ("star_count", "star_num", 32, 64, 64),
        ):
            start = LimitLineEdit(f"start_{key}", settings, min_value=minimum, max_value=maximum,
                                  default_value=minimum, empty_invisible=False)
            end = LimitLineEdit(f"end_{key}", settings, min_value=minimum, max_value=maximum,
                                default_value=end_default, empty_invisible=False)
            for editor in (start, end):
                if key == "seed":
                    editor.setFixedWidth(125)
                else:
                    margins = editor.textMargins()
                    editor.setFixedWidth(2 * (editor.fontMetrics().horizontalAdvance("64")
                                              + margins.left() + margins.right() + 24))
            self.range_widgets.extend((BodyLabel(tr(f"search.main.{label}")), start, BodyLabel(tr("search.main.to")), end))
            self.range_editors.extend((start, end))
        self.resource_label = BodyLabel(tr("search.main.resource_rate"))
        self.resource_combo = AutoFixedConfigComboBox("resource_rate", config_obj=settings, type_input="str",
                                                      items=resource_rate_c, domain="resource_rates")
        self.button_start = PushButton(tr("search.main.start"))
        self.button_start.clicked.connect(self.__on_button_start_clicked)

        self.button_wait = PushButton(tr("search.main.pause"))
        self.button_wait.clicked.connect(self.__on_button_wait_clicked)
        self.button_wait.setEnabled(False)

        self.button_stop = PushButton(tr("search.main.stop"))
        self.button_stop.clicked.connect(self.__on_button_stop_clicked)
        self.button_stop.setEnabled(False)

        self.tree_view = SortTreeWidget()
        self.advanced_view = AdvancedConditionEditor(cfg.config.advanced_search)
        self.search_mode_segment = SegmentedWidget()
        for mode, key in ((0, "range_mode"), (1, "precise_mode")):
            self.search_mode_segment.addItem(str(mode), tr(f"search.status.{key}"),
                                            onClick=lambda checked=False, m=mode: self._on_search_mode_changed(m))
        self.search_mode_segment.setCurrentItem(str(cfg.config.shared_search.search_mode))
        self.condition_mode_segment = SegmentedWidget()
        for mode in ("basic", "advanced"):
            self.condition_mode_segment.addItem(mode, tr(f"search.main.{mode}_mode"),
                                                onClick=lambda checked=False, m=mode: self.set_condition_mode(m))
        self.condition_mode_segment.setCurrentItem(cfg.config.condition_mode)
        for segment in (self.search_mode_segment, self.condition_mode_segment):
            policy = segment.sizePolicy()
            policy.setHorizontalPolicy(QSizePolicy.Policy.Fixed)
            segment.setSizePolicy(policy)

    def __build__(self):
        self.__init__layout__()
        self.__init__widgets__()

        for widget in (self.add_file_button, self.del_file_button, self.seed_count_label,
                       *self.range_widgets, self.resource_label, self.resource_combo):
            policy = widget.sizePolicy()
            policy.setHorizontalPolicy(QSizePolicy.Policy.Fixed)
            widget.setSizePolicy(policy)
            self.topLayout.addWidget(widget)
        self.topLayout.addWidget(self.parameters_button)
        self.topLayout.addWidget(self.parameters_summary, 1)

        self.modeLayout.addWidget(self.search_mode_segment)
        self.modeLayout.addSpacing(12)
        self.modeLayout.addWidget(self.condition_mode_segment)
        self.middleLayout.addWidget(self.tree_view)
        self.middleLayout.addWidget(self.advanced_view)

        self.buttonLayout.addWidget(self.button_start)
        self.buttonLayout.addWidget(self.button_wait)
        self.buttonLayout.addWidget(self.button_stop)

        self.__recover_condition()

    def _edit_search_parameters(self):
        search_config = cfg.config.shared_search
        dialog = SearchParametersDialog(search_config, self)
        if dialog.exec() == QDialog.DialogCode.Accepted:
            for key, value in dialog.selected_values().items():
                setattr(search_config, key, value)
            cfg.save()
            self._refresh_parameters_summary()
        dialog.deleteLater()

    def _refresh_parameters_summary(self):
        count = self.seed_manager.get_seeds_count()
        if cfg.config.condition_mode == "basic":
            self.seed_count_label.setText(tr("search.status.seed_count").format(count=count))
        else:
            self.parameters_summary.setText(search_parameters_summary(cfg.config.shared_search, count))
        self.topLayout.invalidate()
        self._update_top_layout()

    def __recover_condition(self):
        self.tree_view.setVisible(cfg.config.condition_mode == "basic")
        self.advanced_view.setVisible(cfg.config.condition_mode == "advanced")
        galaxy_condition = cfg.config.basic_search.galaxy_condition
        galaxy_leaf = self.tree_view.tree.addLeaf(galaxy_condition)
        for star_condition in galaxy_condition.star_condition:
            star_leaf = galaxy_leaf.addStarLeaf(star_condition)
            for planet_condition in star_condition.planet_condition:
                planet_leaf = star_leaf.addPlanetLeaf(planet_condition)
                for moon_condition in planet_condition.moon_conditions:
                    planet_leaf.addMoonLeaf(moon_condition)
        for planet_condition in galaxy_condition.planet_condition:
            planet_leaf = galaxy_leaf.addPlanetLeaf(planet_condition)
            for moon_condition in planet_condition.moon_conditions:
                planet_leaf.addMoonLeaf(moon_condition)

    def _commit_search_edits(self):
        # 包含行内条件数值；焦点离开时同时提交条件名称的 Qt 编辑器。
        focused = QApplication.focusWidget()
        if focused is not None and self.isAncestorOf(focused):
            focused.clearFocus()
        for editor in self.findChildren(LimitLineEdit):
            if editor.isModified():
                editor.editingFinished.emit()
                editor.setModified(False)

    def set_condition_mode(self, mode: str):
        """运行和暂停期间只切换编辑配置。"""
        if mode not in ("basic", "advanced"):
            raise ValueError(f"不支持的编辑模式: {mode}")
        if mode == cfg.config.condition_mode:
            return
        self._commit_search_edits()
        cfg.config.condition_mode = mode
        self.condition_mode_segment.setCurrentItem(mode)
        self.tree_view.setVisible(mode == "basic")
        self.advanced_view.setVisible(mode == "advanced")
        self.__switch_search_mode(cfg.config.shared_search.search_mode)
        cfg.save()

    def resizeEvent(self, event):
        super().resizeEvent(event)
        self._update_top_layout()

    def _update_top_layout(self):
        required_width = (self.topLayout.sizeHint().width() + self.modeLayout.sizeHint().width()
                          + self.topBarLayout.spacing())
        if not self.parameters_summary.isHidden():
            summary_width = self.parameters_summary.fontMetrics().horizontalAdvance(self.parameters_summary.text())
            required_width += summary_width - self.parameters_summary.sizeHint().width()
        available_width = self.width() - self.searchLayout.contentsMargins().left() - self.searchLayout.contentsMargins().right()
        self.topBarLayout.setDirection(QBoxLayout.LeftToRight if available_width >= required_width
                                       else QBoxLayout.TopToBottom)

    def _on_search_mode_changed(self, mode: int):
        self._commit_search_edits()
        cfg.config.shared_search.search_mode = mode
        self.__switch_search_mode(mode)
        cfg.save()

    def __switch_search_mode(self, mode: int):
        basic = cfg.config.condition_mode == "basic"
        self.topLayout.setAlignment(Qt.AlignLeft if basic else Qt.AlignmentFlag(0))
        for widget in self.range_widgets:
            widget.setVisible(basic and mode == 0)
        if basic:
            for editor in self.range_editors:
                editor.fresh()
            self.resource_combo.fresh()
        self.resource_label.setVisible(basic)
        self.resource_combo.setVisible(basic)
        self.seed_count_label.setVisible(basic and mode != 0)
        self.parameters_button.setVisible(not basic)
        self.parameters_summary.setVisible(not basic)
        for widget in (self.add_file_button, self.del_file_button):
            widget.setVisible(mode != 0)
        self._refresh_parameters_summary()

    def __on_add_file_button_clicked(self):
        if self._task_active or self._importing_seeds:
            return
        file_paths, _ = QFileDialog.getOpenFileNames(
            self.window(),
            tr("search.main.select_csv"),
            '',
            'CSV Files (*.csv);'
        )
        # processEvents 可能重入开始/清空槽；导入结束前禁止启动任务或修改列表。
        self._importing_seeds = True
        try:
            for file_path in file_paths:
                with open(file_path, "r", encoding="utf-8") as f:
                    data = reader(f)
                    for i, row in enumerate(data):
                        try:
                            seed = int(row[0])
                            star_num = int(row[1])
                        except Exception:
                            continue

                        if not (0 <= seed <= 99999999 and 32 <= star_num <= 64):
                            continue

                        self.seed_manager.add_seed(seed, star_num)

                        if i % 1000 == 0:
                            QApplication.processEvents()
        finally:
            self._importing_seeds = False
            self._refresh_parameters_summary()

    def __on_del_file_button_clicked(self):
        if self._task_active or self._importing_seeds:
            return
        self.seed_manager.clear()
        self._refresh_parameters_summary()

    def __on_button_start_clicked(self):
        if self._importing_seeds:
            return
        if self._task_active:
            if not self.search_thread.wait_flag or self.search_thread.end_flag:
                return
            self.search_thread.end_wait()
            self.button_start.setEnabled(False)
            self.button_wait.setEnabled(True)
            return
        self._commit_search_edits()
        settings = cfg.config.shared_search
        if settings.search_mode == 0 and (settings.start_seed > settings.end_seed
                                          or settings.start_star_num > settings.end_star_num):
            dialog = MessageBox(tr("search.main.parameters"), tr("search.main.invalid_range"), self.window())
            dialog.cancelButton.hide()
            dialog.exec()
            return
        if cfg.config.condition_mode == "advanced" and not self.advanced_view.validate_condition():
            return
        self.search_thread.prepare_task(cfg.config)
        task_config = self.search_thread.task_config
        search_config = task_config.shared_search
        if search_config.search_mode == 1 and self.seed_manager.get_seeds_count() == 0:
            log.info("当前无可搜索种子，请先导入种子文件或修改搜索范围")
            return

        if search_config.result_write_mode == "overwrite":
            output_path = Path(search_config.result_filename).absolute()
            if output_path.is_file():
                dialog = MessageBox(
                    tr("search.main.overwrite_title"),
                    tr("search.main.overwrite_message").format(path=output_path),
                    self.window(),
                )
                dialog.yesButton.setText(tr("search.main.start"))
                dialog.cancelButton.setText(tr("common.cancel"))
                if not dialog.exec():
                    return

        seeds = (search_config.start_seed, search_config.end_seed)
        star_nums = (search_config.start_star_num, search_config.end_star_num)
        # self.userLayout.seeds = seeds

        log.info("开始搜索")
        self.button_start.setEnabled(False)
        if search_config.search_mode == 0:
            task_num = (seeds[1]-seeds[0]+1)*(star_nums[1]-star_nums[0]+1)
        else:
            task_num = self.seed_manager.get_seeds_count()
        if task_num > 1000000000:
            self.userLayout.progressBar.setMaximum(task_num // 10)
        else:
            self.userLayout.progressBar.setMaximum(task_num)
        self.userLayout.seedInfoLabel.setText("")
        # log.debug(self.userLayout.progressBar.maximum())
        self.search_thread.end_flag = False
        self.search_thread.wait_flag = False
        self._task_active = True
        self.search_thread.start()
        self.button_stop.setEnabled(True)
        self.button_wait.setEnabled(True)

    def __on_button_wait_clicked(self):
        if not self._task_active or self.search_thread.end_flag:
            return
        self.search_thread.start_wait()
        self.button_wait.setEnabled(False)
        self.button_start.setEnabled(True)

    def __on_button_stop_clicked(self):
        if not self._task_active:
            return
        self.search_thread.terminate()
        self.button_start.setEnabled(False)
        self.button_wait.setEnabled(False)
        self.button_stop.setEnabled(False)

    def _on_search_finish(self):
        self._task_active = False
        self.button_start.setEnabled(True)
        self.button_stop.setEnabled(False)
        self.button_wait.setEnabled(False)

