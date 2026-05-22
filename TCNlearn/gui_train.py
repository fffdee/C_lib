"""
gui_train.py – TCN Training Visualizer
PyQt5 主窗口：启动/停止训练、实时绘制 Loss 曲线、训练结束后展示推理对比。

布局：
  ┌──────────────────────────────────────────────────────────┐
  │  [工具栏]  EXE路径   [编译]  [开始/停止]  进度条          │
  ├───────────────────────┬──────────────────────────────────┤
  │   Loss 曲线           │   Pred vs Target 推理曲线         │
  ├───────────────────────┴──────────────────────────────────┤
  │   日志输出区域（QPlainTextEdit）                          │
  └──────────────────────────────────────────────────────────┘
"""

import os
import subprocess
import sys

from PyQt5.QtCore import Qt, QSize
from PyQt5.QtGui import QFont, QColor, QPalette, QIcon
from PyQt5.QtWidgets import (
    QApplication, QMainWindow, QWidget,
    QHBoxLayout, QVBoxLayout, QSplitter,
    QLabel, QLineEdit, QPushButton, QProgressBar,
    QPlainTextEdit, QFileDialog, QMessageBox,
    QAction, QToolBar, QStatusBar, QRadioButton, QButtonGroup,
)

from plot_widget import LossPlotWidget, InferencePlotWidget
from train_process import TrainProcess


# ======================================================================
# 全局暗色调色板
# ======================================================================
_DARK_QSS = """
QMainWindow, QWidget {
    background-color: #1e1e2e;
    color: #cdd6f4;
}
QToolBar {
    background-color: #181825;
    border-bottom: 1px solid #313244;
    spacing: 6px;
    padding: 4px;
}
QLineEdit {
    background-color: #313244;
    border: 1px solid #45475a;
    border-radius: 4px;
    padding: 3px 6px;
    color: #cdd6f4;
}
QLineEdit:focus { border-color: #89b4fa; }
QPushButton {
    background-color: #313244;
    border: 1px solid #45475a;
    border-radius: 4px;
    padding: 4px 14px;
    color: #cdd6f4;
    min-width: 72px;
}
QPushButton:hover  { background-color: #45475a; }
QPushButton:pressed{ background-color: #585b70; }
QPushButton#btn_start { background-color: #40a02b; border-color: #40a02b; color:#fff; }
QPushButton#btn_start:hover  { background-color: #4ac032; }
QPushButton#btn_stop  { background-color: #d20f39; border-color: #d20f39; color:#fff; }
QPushButton#btn_stop:hover   { background-color: #e5174a; }
QPushButton#btn_compile { background-color: #1e66f5; border-color: #1e66f5; color:#fff; }
QPushButton#btn_compile:hover { background-color: #2878ff; }
QProgressBar {
    background-color: #313244;
    border: 1px solid #45475a;
    border-radius: 4px;
    height: 14px;
    text-align: center;
    color: #cdd6f4;
    font-size: 10px;
}
QProgressBar::chunk { background-color: #89b4fa; border-radius: 3px; }
QPlainTextEdit {
    background-color: #11111b;
    color: #a6e3a1;
    font-family: Consolas, Courier New, monospace;
    font-size: 11px;
    border: 1px solid #313244;
}
QRadioButton { color: #cdd6f4; spacing: 4px; }
QRadioButton::indicator { width: 13px; height: 13px; }
QSplitter::handle { background-color: #313244; }
QStatusBar { background-color: #181825; color: #6c7086; font-size: 11px; }
QLabel { color: #cdd6f4; }
"""

# EXE 默认路径（与脚本同目录）
_DEFAULT_EXE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "tcn_train.exe")
# Python 训练脚本默认路径
_DEFAULT_PY  = os.path.join(os.path.dirname(os.path.abspath(__file__)), "tcn_train_py.py")
# 项目目录
_PROJ_DIR    = os.path.dirname(os.path.abspath(__file__))


# ======================================================================
class MainWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("TCN Training Visualizer")
        self.resize(1200, 750)

        self._trainer = TrainProcess(self)
        self._total_epochs = 2000
        self._current_epoch = 0

        self._build_ui()
        self._connect_signals()

    # ------------------------------------------------------------------
    # UI 构建
    # ------------------------------------------------------------------
    def _build_ui(self):
        # ---- 工具栏 ----
        toolbar = QToolBar("Main Toolbar", self)
        toolbar.setMovable(False)
        toolbar.setIconSize(QSize(16, 16))
        self.addToolBar(toolbar)

        # 模式选择
        toolbar.addWidget(QLabel(" 模式: "))
        self._radio_py  = QRadioButton("Python")
        self._radio_exe = QRadioButton("C EXE")
        self._radio_py.setChecked(True)
        grp = QButtonGroup(self)
        grp.addButton(self._radio_py,  0)
        grp.addButton(self._radio_exe, 1)
        toolbar.addWidget(self._radio_py)
        toolbar.addWidget(self._radio_exe)
        grp.buttonClicked.connect(self._on_mode_changed)

        toolbar.addSeparator()

        # 路径输入
        self._lbl_path = QLabel(" 脚本: ")
        toolbar.addWidget(self._lbl_path)
        self._edit_path = QLineEdit(_DEFAULT_PY)
        self._edit_path.setFixedWidth(320)
        toolbar.addWidget(self._edit_path)

        btn_browse = QPushButton("浏览…")
        btn_browse.setFixedWidth(60)
        btn_browse.clicked.connect(self._browse_path)
        toolbar.addWidget(btn_browse)

        toolbar.addSeparator()

        self._btn_compile = QPushButton("编译 C")
        self._btn_compile.setObjectName("btn_compile")
        self._btn_compile.setEnabled(False)   # Python 模式下禁用
        toolbar.addWidget(self._btn_compile)

        self._btn_start = QPushButton("开始训练")
        self._btn_start.setObjectName("btn_start")
        toolbar.addWidget(self._btn_start)

        self._btn_stop = QPushButton("停止")
        self._btn_stop.setObjectName("btn_stop")
        self._btn_stop.setEnabled(False)
        toolbar.addWidget(self._btn_stop)

        toolbar.addWidget(QLabel("  进度: "))
        self._progress = QProgressBar()
        self._progress.setRange(0, 2000)
        self._progress.setValue(0)
        self._progress.setFixedWidth(220)
        toolbar.addWidget(self._progress)

        self._lbl_loss = QLabel("  Loss: —")
        self._lbl_loss.setFixedWidth(160)
        toolbar.addWidget(self._lbl_loss)

        # ---- 中央区域 ----
        central = QWidget(self)
        self.setCentralWidget(central)
        root_layout = QVBoxLayout(central)
        root_layout.setContentsMargins(6, 6, 6, 4)
        root_layout.setSpacing(4)

        # 上方：两个图并排
        h_splitter = QSplitter(Qt.Horizontal)
        self._loss_plot  = LossPlotWidget()
        self._infer_plot = InferencePlotWidget()
        h_splitter.addWidget(self._loss_plot)
        h_splitter.addWidget(self._infer_plot)
        h_splitter.setSizes([580, 580])

        # 下方：日志
        self._log = QPlainTextEdit()
        self._log.setReadOnly(True)
        self._log.setMaximumBlockCount(4000)
        self._log.setFixedHeight(180)

        v_splitter = QSplitter(Qt.Vertical)
        v_splitter.addWidget(h_splitter)
        v_splitter.addWidget(self._log)
        v_splitter.setSizes([500, 180])

        root_layout.addWidget(v_splitter)

        # ---- 状态栏 ----
        self._status = QStatusBar(self)
        self.setStatusBar(self._status)
        self._status.showMessage("就绪")

    # ------------------------------------------------------------------
    # 信号连接
    # ------------------------------------------------------------------
    def _connect_signals(self):
        self._btn_start.clicked.connect(self._on_start)
        self._btn_stop.clicked.connect(self._on_stop)
        self._btn_compile.clicked.connect(self._on_compile)

        self._trainer.epoch_received.connect(self._on_epoch)
        self._trainer.inference_received.connect(self._on_inference)
        self._trainer.log_received.connect(self._on_log)
        self._trainer.started.connect(self._on_train_started)
        self._trainer.finished.connect(self._on_train_finished)

    # ------------------------------------------------------------------
    # 槽函数
    # ------------------------------------------------------------------
    def _on_mode_changed(self, btn):
        """切换 Python / C EXE 模式时更新路径输入框和按钮状态。"""
        if self._radio_py.isChecked():
            self._lbl_path.setText(" 脚本: ")
            self._edit_path.setText(_DEFAULT_PY)
            self._btn_compile.setEnabled(False)
        else:
            self._lbl_path.setText(" EXE: ")
            self._edit_path.setText(_DEFAULT_EXE)
            self._btn_compile.setEnabled(True)

    def _browse_path(self):
        if self._radio_py.isChecked():
            path, _ = QFileDialog.getOpenFileName(
                self, "选择 Python 训练脚本", _PROJ_DIR,
                "Python Script (*.py);;All Files (*)"
            )
        else:
            path, _ = QFileDialog.getOpenFileName(
                self, "选择 tcn_train.exe", _PROJ_DIR,
                "Executable (*.exe);;All Files (*)"
            )
        if path:
            self._edit_path.setText(path)

    def _on_compile(self):
        """调用 gcc 重新编译 C 程序。"""
        self._log.appendPlainText("[编译] 正在编译 tcn_train.exe ...")
        self._btn_compile.setEnabled(False)
        try:
            result = subprocess.run(
                [
                    "gcc", "-Wall", "-Wextra", "-O2", "-std=c99",
                    "tcn_train.c", "tcn.c", "activation.c",
                    "loss.c", "gsd.c", "utils.c",
                    "-lm", "-o", "tcn_train.exe",
                ],
                cwd=_PROJ_DIR,
                capture_output=True,
                text=True,
                timeout=60,
            )
            if result.returncode == 0:
                self._log.appendPlainText("[编译] 成功！")
                self._status.showMessage("编译成功")
            else:
                self._log.appendPlainText("[编译] 失败：\n" + result.stderr)
                self._status.showMessage("编译失败")
        except FileNotFoundError:
            self._log.appendPlainText("[编译] 未找到 gcc，请确认已安装并加入 PATH")
        except subprocess.TimeoutExpired:
            self._log.appendPlainText("[编译] 超时")
        finally:
            self._btn_compile.setEnabled(True)

    def _on_start(self):
        path = self._edit_path.text().strip()
        if not os.path.isfile(path):
            QMessageBox.warning(self, "错误", f"找不到文件：\n{path}")
            return
        # 重置
        self._loss_plot.clear()
        self._infer_plot.clear()
        self._log.clear()
        self._current_epoch = 0
        self._progress.setValue(0)
        self._lbl_loss.setText("  Loss: —")

        if self._radio_py.isChecked():
            self._trainer.start_python(path)
        else:
            self._trainer.start(path)

    def _on_stop(self):
        self._trainer.stop()

    def _on_train_started(self):
        self._btn_start.setEnabled(False)
        self._btn_stop.setEnabled(True)
        self._status.showMessage("训练中…")

    def _on_train_finished(self, exit_code: int):
        self._btn_start.setEnabled(True)
        self._btn_stop.setEnabled(False)
        msg = "训练完成" if exit_code == 0 else f"训练异常退出（code={exit_code}）"
        self._status.showMessage(msg)
        self._log.appendPlainText(f"\n[系统] {msg}")

    def _on_epoch(self, epoch: int, total: int, loss: float):
        self._current_epoch = epoch
        self._total_epochs  = total
        self._progress.setMaximum(total)
        self._progress.setValue(epoch)
        self._lbl_loss.setText(f"  Loss: {loss:.6f}")
        self._loss_plot.append(epoch, loss)

    def _on_inference(self, ts: list, preds: list, targets: list):
        self._infer_plot.update(ts, preds, targets)

    def _on_log(self, line: str):
        # 过滤推理的纯数字数据行，避免日志刷屏
        stripped = line.strip()
        if stripped and stripped[0].isdigit():
            return
        self._log.appendPlainText(line)
        # 自动滚动到底部
        sb = self._log.verticalScrollBar()
        sb.setValue(sb.maximum())


# ======================================================================
def main():
    app = QApplication(sys.argv)
    app.setStyle("Fusion")

    # 设置暗色调色板基底，让 QSS 生效更干净
    palette = QPalette()
    palette.setColor(QPalette.Window, QColor("#1e1e2e"))
    palette.setColor(QPalette.WindowText, QColor("#cdd6f4"))
    app.setPalette(palette)
    app.setStyleSheet(_DARK_QSS)

    # 解决 Windows 上 matplotlib 中文字体警告
    import matplotlib
    matplotlib.rcParams["font.family"] = ["DejaVu Sans", "Microsoft YaHei", "sans-serif"]
    matplotlib.rcParams["axes.unicode_minus"] = False

    win = MainWindow()
    win.show()
    sys.exit(app.exec_())


if __name__ == "__main__":
    main()
