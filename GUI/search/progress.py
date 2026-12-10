from collections import deque
import ntpath
import os

from PySide6.QtWidgets import QVBoxLayout, QHBoxLayout, QFileDialog
from PySide6.QtGui import QDesktopServices
from PySide6.QtCore import QDir, Qt, QUrl
from qfluentwidgets import PushButton, BodyLabel, ProgressBar, CaptionLabel, LineEdit, SegmentedWidget

from GUI.Messenger import SearchMessages
from config import cfg
from language import tr

class UserLayout(QVBoxLayout):
    def __init__(self):
        super().__init__()
        self.userButtonsLayout = QHBoxLayout()

        self.addLayout(self.userButtonsLayout)
        self.addStretch()

        self.quick_check_segment = SegmentedWidget()
        for mode in ("standard", "quick"):
            self.quick_check_segment.addItem(
                mode, tr(f"search.status.{mode}_mode"),
                onClick=lambda checked=False, quick=mode == "quick": self._set_quick_check(quick),
            )
        self.quick_check_segment.setCurrentItem("quick" if cfg.config.shared_search.quick_check else "standard")
        self.userButtonsLayout.addWidget(self.quick_check_segment)

        self.openResultsButton = PushButton(tr("search.status.open_results_folder"))
        self.openResultsButton.clicked.connect(
            lambda: QDesktopServices.openUrl(QUrl.fromLocalFile(QDir.currentPath()))
        )
        self.userButtonsLayout.addWidget(self.openResultsButton)

        self.outputFileLabel = BodyLabel(tr("search.status.output_file_name"))
        self.userButtonsLayout.addWidget(self.outputFileLabel)
        self.outputFileLine = LineEdit()
        self.outputFileLine.setFixedWidth(self.outputFileLine.sizeHint().width())
        self.outputFileLine.setText(cfg.config.shared_search.save_name)
        self.outputFileLine.editingFinished.connect(self._update_output_filename)
        self.userButtonsLayout.addWidget(self.outputFileLine, 1)

        self.barVLayout = QVBoxLayout()
        self.barLabelLayout = QHBoxLayout()
        self.seedInfoLabel = CaptionLabel("")
        self.barLabelLayout.addWidget(self.seedInfoLabel)
        self.barLabel = CaptionLabel("")
        self.barLabelLayout.addWidget(self.barLabel)
        self.barLabelLayout.setAlignment(self.barLabel, Qt.AlignRight)
        self.barLabelLayout.setAlignment(self.seedInfoLabel, Qt.AlignCenter)


        self.barVLayout.addLayout(self.barLabelLayout)
        self.progressBar = ProgressBar()
        self.progressBar.setValue(0)
        self.progressBar.setFixedHeight(9)
        self.barVLayout.addWidget(self.progressBar)
        self.userButtonsLayout.addLayout(self.barVLayout, 1)

        self.setContentsMargins(7, 0, 7, 7)

        SearchMessages.search_progress_info.connect(self._update_progress)
        SearchMessages.new_find_seed.connect(self._update_last_seed)

        self.progress_cache = deque(maxlen=1000)

    def update_output_filename_width(self, extra_window_width: int):
        width = self.outputFileLine.minimumWidth() + max(0, extra_window_width) // 3
        self.outputFileLine.setMaximumWidth(width)

    def _set_quick_check(self, quick: bool):
        cfg.config.shared_search.quick_check = quick
        cfg.save()

    def _update_output_filename(self):
        filename = self.outputFileLine.text() or "seed"
        output_name = filename + ".csv"
        # Windows 的单个文件名最多包含 255 个 UTF-16 码元，含扩展名。
        if (any(char in filename for char in "/\\:") or ntpath.isreserved(filename)
                or len(output_name.encode("utf-16-le", errors="surrogatepass")) > 255 * 2
                or os.path.isdir(filename) or os.path.isdir(output_name)):
            message = tr("search.status.invalid_file_name")
            self.outputFileLine.setText("")
            self.outputFileLine.setPlaceholderText(message)
            self.outputFileLine.setToolTip(message)
            return
        self.outputFileLine.setPlaceholderText("")
        self.outputFileLine.setToolTip("")
        cfg.config.shared_search.save_name = filename
        cfg.save()

    def _update_last_seed(self, total_seed_num: int, last_seed_id: int, last_star_num: int):
        self.seedInfoLabel.setText(tr("search.status.found_summary").format(total_seed_num=total_seed_num, last_seed_id=last_seed_id, last_star_num=last_star_num))

    def _update_progress(self, finish_task: int, total_task: int, use_time: float):
        if finish_task < total_task:
            if total_task > 1000000000:
                self.progressBar.setValue(finish_task // 10)
            else:
                self.progressBar.setValue(finish_task)

            progress_str = tr("search.status.progress").format(finish_task=finish_task, total_task=total_task, percent=finish_task * 100 // total_task)
            remain_time_str = self.get_remain_time_str(finish_task, total_task, use_time)
            self.barLabel.setText(progress_str + "  " + remain_time_str)
        elif finish_task == total_task:
            self.progressBar.setValue(self.progressBar.maximum())
            self.barLabel.setText(tr("search.status.completed").format(time=self.get_format_time_str(use_time)))
        else:
            raise ValueError(f"finish_task={finish_task}不能大于total_task={total_task}！")

    def get_remain_time_str(self, batch_id: int, total_batch: int, use_time: float) -> str:
        if self.progress_cache and (batch_id < self.progress_cache[-1][0] or use_time < self.progress_cache[-1][1]):
            self.progress_cache.clear()
        if len(self.progress_cache) == 0 or batch_id > self.progress_cache[-1][0]:
            self.progress_cache.append((batch_id, use_time))
        while use_time - self.progress_cache[0][1] > 60 and len(self.progress_cache) > 1:
            self.progress_cache.popleft()
        cost_time_str = self.get_format_time_str(use_time)
        leave_time_str = "?"
        speed_str = "?seed/s"
        if batch_id <= 0:
            self.progress_cache.clear()
            self.progress_cache.append((batch_id, use_time))
        else:
            last_batch_id, last_use_time = self.progress_cache[0]
            elapsed = use_time - last_use_time
            completed = batch_id - last_batch_id
            if elapsed > 0 and completed > 0:
                speed = completed / elapsed
                leave_time_str = self.get_format_time_str((total_batch-batch_id)/speed)
                if speed >= 100:
                    speed_str = f"{speed:.1f}seed/s"
                elif speed >= 1:
                    speed_str = f"{speed:.2f}seed/s"
                else:
                    speed_str = f"{1/speed:.2f}s/seed"

        return f"[{cost_time_str}<{leave_time_str}, {speed_str}]"

    def get_format_time_str(self, time_second:float):
        time_second = int(time_second)
        hours = time_second // 3600
        minutes = (time_second % 3600) // 60
        seconds = time_second % 60
        if hours > 0:
            return f"{hours}:{minutes:02d}:{seconds:02d}"
        else:
            return f"{minutes:02d}:{seconds:02d}"
