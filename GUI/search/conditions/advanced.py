from html import escape

from PySide6.QtCore import QSize, Qt
from PySide6.QtGui import QFont, QFontMetricsF
from PySide6.QtWidgets import QWidget, QVBoxLayout, QHBoxLayout, QTreeWidgetItem, QHeaderView, QSizePolicy
from qfluentwidgets import BodyLabel, FluentIcon, RoundMenu, Action, PushButton, ComboBox, SegmentedWidget, setFont

from config import cfg
from config.cfg_dict_tying import (
    AdvancedLogicNode, AdvancedStarNode, AdvancedPlanetNode, AdvancedBondNode,
    AdvancedMineralNode, PlanetCondition, VeinsName,
)
from language import tr, tr_domain
from ...Compoents.Widgets.labels import HelpLabel
from ...Compoents.Widgets.line_edit import LimitLineEdit
from ...dsp_icons import AppIcons
from .tree import SortTree
from .fields import SettingsTreeLeave, LeaveBase, TreeWidgetLeave, moon_parent_planet_types, moon_parent_singularity
from .advanced_settings import AdvancedSettingsWindow, advanced, condition_summaries
from ..config_to_condition import config_to_advanced_condition


class SummaryLabel(BodyLabel):
    def __init__(self):
        super().__init__()
        self.summaries = []
        self.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        self.setTextFormat(Qt.RichText)

    def set_summaries(self, summaries):
        self.summaries = []
        for fields in summaries:
            runs = []
            for index, (title, value) in enumerate(fields):
                if index:
                    runs.append((" · ", False))
                if title:
                    runs.append((title, True))
                if value:
                    runs.append(((" " if title else "") + value, False))
            self.summaries.append(runs)
        self.setToolTip("<qt>" + self._html(self.summaries[0]) + "</qt>")
        self._update_text()

    @staticmethod
    def _html(runs):
        return "".join(f"<b>{escape(text)}</b>" if bold else escape(text) for text, bold in runs)

    def _update_text(self):
        if not self.summaries:
            return
        bold_font = QFont(self.font())
        bold_font.setBold(True)
        metrics = (QFontMetricsF(self.font(), self), QFontMetricsF(bold_font, self))
        width = self.contentsRect().width()
        for runs in self.summaries:
            if sum(metrics[bold].horizontalAdvance(text) for text, bold in runs) <= width:
                self.setText(self._html(runs))
                return
        remaining = width - metrics[False].horizontalAdvance("…")
        visible = []
        if remaining >= 0:
            for text, bold in runs:
                advance = metrics[bold].horizontalAdvance(text)
                if advance > remaining:
                    prefix = metrics[bold].elidedText(text + "…", Qt.ElideRight, remaining + metrics[bold].horizontalAdvance("…"))
                    visible.append((prefix.removesuffix("…"), bold))
                    break
                visible.append((text, bold))
                remaining -= advance
            visible.append(("…", False))
        self.setText(self._html(visible))

    def resizeEvent(self, event):
        super().resizeEvent(event)
        self._update_text()


class AdvancedTree(SortTree):
    def __init__(self, editor):
        super().__init__(editor)
        self.editor = editor
        self.setUniformRowHeights(False)
        self.header().setSectionResizeMode(0, QHeaderView.Fixed)
        self.setColumnWidth(0, 200)

    def on_custom_context_menu_requested(self, pos):
        item = self.itemAt(pos)
        if item is not None:
            self.editor.show_menu(item, self.viewport().mapToGlobal(pos))


class AdvancedConditionEditor(QWidget):
    def __init__(self, config_obj, parent=None):
        super().__init__(parent)
        self.config_obj = config_obj
        layout = QVBoxLayout(self)
        self.tree = AdvancedTree(self)
        self.tree.setBorderVisible(True)
        self.tree.setBorderRadius(8)
        self.tree.itemChanged.connect(self._item_changed)
        self.warningLabel = BodyLabel()
        self.warningLabel.setTextColor("#c42b1c", "#ff99a4")
        self.warningLabel.setWordWrap(True)
        layout.addWidget(self.warningLabel)
        layout.addWidget(self.tree)
        layout.addLayout(QHBoxLayout())
        self.rebuild()

    def validate_condition(self):
        try:
            config_to_advanced_condition(self.config_obj.condition)
        except ValueError as error:
            self.warningLabel.setText(str(error))
            self.warningLabel.show()
            return False
        self.warningLabel.hide()
        return True

    def rebuild(self):
        self.tree.blockSignals(True)
        try:
            self.tree.clear()
            self._build_node(self.config_obj.condition, None)
            self.tree.expandAll()
        finally:
            self.tree.blockSignals(False)
        self.validate_condition()

    def _structure_changed(self):
        cfg.save()
        self.rebuild()

    def _item_changed(self, item, column):
        if column != 0:
            return
        node = item.node
        node.checked = item.checkState(0) == Qt.Checked
        if hasattr(node, "custom_name") and item.text(0) != item.display_name:
            node.custom_name = item.text(0)
            item.display_name = item.text(0)
        self._refresh(item)
        cfg.save()
        self.validate_condition()

    def _refresh(self, item):
        if item.kind in ("star", "planet", "moon"):
            item.summary.set_summaries(condition_summaries(item.node, item.kind, item.endpoint, item.has_index_range))

    def _edit(self, item):
        dialog = AdvancedSettingsWindow(self.window(), item.node, item.kind, item.text(0), item.endpoint, item.has_index_range)
        if dialog.exec():
            self._refresh(item)
            cfg.save()
            self.validate_condition()
        dialog.deleteLater()

    def _build_node(self, node, parent, siblings=None):
        kind = node.kind
        row_node = node.condition if kind in ("star", "planet") else node
        item = self._row(row_node, kind, parent, siblings, node)
        if kind in ("star", "planet"):
            self._build_children(item)
            return
        layout = self.tree.itemWidget(item, 1).layout()
        add = item.manageButtons.addPlanetButton
        if node.kind == "logic":
            operations = ("all", "any", "at_least", "not")
            combo = ComboBox()
            setFont(combo, 12)
            combo.addItems([tr(f"search.advanced.{key}") for key in operations])
            combo.setCurrentIndex(operations.index(node.operation))
            layout.addWidget(combo)
            minimum = LimitLineEdit("minimum", node, min_value=1, max_value=65535,
                                    default_value=1, empty_invisible=False)
            minimum.setMaximumWidth(96)
            minimum.setFixedHeight(28)
            layout.addWidget(minimum)
            minimum.setVisible(node.operation == "at_least")
            add.setEnabled(node.operation != "not" or not node.children)

            def change_operation(index):
                operation = operations[index]
                if operation == "not" and len(node.children) > 1:
                    combo.blockSignals(True)
                    combo.setCurrentIndex(operations.index(node.operation))
                    combo.blockSignals(False)
                    self.warningLabel.setText(advanced("not_one"))
                    self.warningLabel.show()
                    return
                node.operation = operation
                minimum.setVisible(operation == "at_least")
                add.setEnabled(operation != "not" or not node.children)
                cfg.save()
                self.validate_condition()

            combo.currentIndexChanged.connect(change_operation)
            minimum.editingFinished.connect(self.validate_condition)
            layout.addWidget(BodyLabel(tr("search.advanced.children_count").format(count=len(node.children))))
            layout.addStretch()
            for child in node.children:
                self._build_node(child, item, node.children)
        elif node.kind == "mineral":
            add.hide()
            for key in ("veins_point", "veins_amount"):
                layout.addWidget(SettingsTreeLeave(
                    buttonText=tr(f"search.condition_tree.buttons.{key}"),
                    config_obj=node,
                    config_key=f"{key}_condition",
                    items=VeinsName().model_dump(),
                    display_title=tr(f"search.condition_tree.settings.galaxy_{key}_title"),
                    description=tr(f"search.condition_tree.settings.galaxy_{key}_description"),
                ))
            layout.addStretch()
        else:
            add.setHidden(True)
            layout.addWidget(HelpLabel(advanced("bond_help"), fit_to_screen=True))
            layout.addWidget(BodyLabel(tr("search.advanced.distance")))
            distance = LimitLineEdit("distance", node, "float", min_value=0, max_value=1e9,
                                     default_value=1000.0, empty_invisible=False)
            distance.setMaximumWidth(96)
            distance.setFixedHeight(28)
            layout.addWidget(distance)
            layout.addWidget(BodyLabel(tr("search.advanced.bond_count")))
            count = LimitLineEdit("satisfy_num", node, min_value=1, max_value=2147483647,
                                  default_value=1, empty_invisible=False)
            count.setMaximumWidth(96)
            count.setFixedHeight(28)
            layout.addWidget(count)
            for key in ("con1", "con2"):
                endpoint = getattr(node, key)
                layout.addWidget(BodyLabel(tr(f"search.advanced.{key}")))
                segment = SegmentedWidget()
                for kind in ("star", "planet"):
                    button = segment.addItem(kind, tr(f"search.advanced.{kind}"),
                                             onClick=lambda checked=False, ep=endpoint, k=kind:
                                             self._change_endpoint(ep, k))
                    setFont(button, 12)
                segment.setCurrentItem(endpoint.kind)
                layout.addWidget(segment)
                core = self._row(getattr(endpoint, endpoint.kind), endpoint.kind, item, endpoint=True)
                self._build_children(core)
            layout.addStretch()

    def _change_endpoint(self, endpoint, kind):
        if endpoint.kind == kind:
            return
        endpoint.kind = kind
        self._structure_changed()

    def _build_children(self, item):
        if item.kind == "star":
            for planet in item.node.planet_condition:
                child = self._row(planet, "planet", item, item.node.planet_condition, planet)
                self._build_children(child)
        elif item.kind == "planet":
            for moon in item.node.moon_conditions:
                self._row(moon, "moon", item, item.node.moon_conditions, moon)

    def _row(self, node, kind, parent, siblings=None, member=None, endpoint=False):
        item = QTreeWidgetItem(parent or self.tree)
        item.kind, item.node, item.endpoint = kind, node, endpoint
        item.has_index_range = kind == "star" or (kind == "planet" and parent is not None and parent.kind == "star")
        item.siblings, item.member = siblings, member
        name = getattr(node, "custom_name", None)
        item.display_name = tr_domain("condition_names", name) if name is not None else advanced(kind)
        item.setText(0, item.display_name)
        if hasattr(node, "custom_name"):
            item.setFlags(item.flags() | Qt.ItemIsEditable)
        item.setCheckState(0, Qt.Checked if node.checked else Qt.Unchecked)
        item.setSizeHint(0, QSize(0, 40))
        widget = LeaveBase()
        layout = QHBoxLayout(widget)
        layout.setContentsMargins(0, 0, 0, 0)
        if kind in ("star", "planet", "moon"):
            layout.setContentsMargins(0, 0, 6, 0)
            settings = PushButton(FluentIcon.SETTING, advanced("edit"))
            setFont(settings, 12)
            settings.clicked.connect(lambda: self._edit(item))
            layout.addWidget(settings)
            item.summary = SummaryLabel()
            layout.addWidget(item.summary, 1)
        self.tree.setItemWidget(item, 1, widget)
        manage = item.manageButtons = TreeWidgetLeave()
        manage.addButton.hide()
        add = manage.addPlanetButton
        add.setVisible(kind in ("logic", "star", "planet"))
        if kind == "logic":
            add.setIcon(FluentIcon.ADD)
            add.setToolTip(advanced("add"))
            add.clicked.connect(lambda: self.show_menu(item, add.mapToGlobal(add.rect().bottomLeft()), False))
        elif kind in ("star", "planet"):
            child = "moon" if kind == "planet" else "planet"
            add.setToolTip(tr(f"search.condition_tree.tooltips.add_{child}"))
            add.setIcon(AppIcons.MOON if kind == "planet" else AppIcons.PLANET)
            add.clicked.connect(lambda: self._add_child(item))
        for button in (add, manage.delButton):
            policy = button.sizePolicy()
            policy.setRetainSizeWhenHidden(True)
            button.setSizePolicy(policy)
        manage.delButton.setVisible(siblings is not None)
        manage.delButton.clicked.connect(lambda: self._remove(item))
        self.tree.setItemWidget(item, 2, manage)
        self._refresh(item)
        return item

    def _add_child(self, item):
        if item.kind == "star":
            item.node.planet_condition.append(PlanetCondition())
        else:
            planet = item.node
            planet.planet_type = [v for v in planet.planet_type if v in moon_parent_planet_types]
            planet.singularity = [v for v in planet.singularity if v in moon_parent_singularity]
            planet.moon_conditions.append(PlanetCondition(custom_name="卫星条件"))
        self._structure_changed()

    def _remove(self, item):
        for index, child in enumerate(item.siblings):
            if child is item.member:
                item.siblings.pop(index)
                break
        self._structure_changed()

    def add_node(self, parent_node, kind):
        if parent_node.operation == "not" and parent_node.children:
            self.warningLabel.setText(advanced("not_one"))
            self.warningLabel.show()
            return
        constructors = {"logic": AdvancedLogicNode, "star": AdvancedStarNode,
                        "planet": AdvancedPlanetNode, "mineral": AdvancedMineralNode,
                        "bond": AdvancedBondNode}
        parent_node.children.append(constructors[kind]())
        self._structure_changed()

    def show_menu(self, item, position, allow_delete=True):
        menu = RoundMenu(parent=self)

        def action(text, callback):
            entry = Action(text)
            entry.triggered.connect(lambda checked=False: callback())
            menu.addAction(entry)

        if item.kind == "logic" and (item.node.operation != "not" or not item.node.children):
            for kind in ("logic", "star", "planet", "mineral", "bond"):
                action(advanced("add_type").format(kind=advanced(kind)),
                       lambda k=kind: self.add_node(item.node, k))
        elif item.kind in ("star", "planet"):
            child = "planet" if item.kind == "star" else "moon"
            action(tr(f"search.condition_tree.menu.add_{child}"), lambda: self._add_child(item))
        if allow_delete and item.siblings is not None:
            action(tr("search.condition_tree.menu.delete"), lambda: self._remove(item))
        if menu.menuActions():
            menu.closedSignal.connect(menu.deleteLater)
            menu.exec(position)
        else:
            menu.deleteLater()
