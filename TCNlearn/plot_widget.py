"""
plot_widget.py – 将 Matplotlib 图表嵌入 PyQt5 的两个独立组件：
  • LossPlotWidget    – 实时显示训练 Loss 曲线
  • InferencePlotWidget – 显示推理完成后 pred vs target 对比曲线
"""

import numpy as np
from matplotlib.backends.backend_qt5agg import FigureCanvasQTAgg as FigureCanvas
from matplotlib.figure import Figure
from PyQt5.QtWidgets import QWidget, QVBoxLayout, QSizePolicy


# ======================================================================
# 公共基类
# ======================================================================
class _BasePlot(QWidget):
    def __init__(self, title: str, parent=None):
        super().__init__(parent)
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)

        fig = Figure(tight_layout=True, facecolor="#1e1e2e")
        self._canvas = FigureCanvas(fig)
        self._canvas.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)

        self._ax = fig.add_subplot(111)
        self._style_ax(self._ax, title)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.addWidget(self._canvas)

    @staticmethod
    def _style_ax(ax, title: str):
        ax.set_facecolor("#13131f")
        ax.set_title(title, color="#cdd6f4", fontsize=10, pad=6)
        ax.tick_params(colors="#cdd6f4", labelsize=8)
        for spine in ax.spines.values():
            spine.set_edgecolor("#45475a")
        ax.xaxis.label.set_color("#cdd6f4")
        ax.yaxis.label.set_color("#cdd6f4")
        ax.grid(color="#313244", linestyle="--", linewidth=0.5, alpha=0.7)


# ======================================================================
# 损失曲线
# ======================================================================
class LossPlotWidget(_BasePlot):
    """逐 epoch 更新的 Loss 折线图。"""

    def __init__(self, parent=None):
        super().__init__("Training Loss", parent)
        self._epochs: list[int]  = []
        self._losses: list[float] = []

        ax = self._ax
        ax.set_xlabel("Epoch")
        ax.set_ylabel("MSE Loss")
        (self._line,) = ax.plot([], [], color="#89b4fa", linewidth=1.2,
                                label="train loss")
        ax.legend(facecolor="#1e1e2e", labelcolor="#cdd6f4",
                  fontsize=8, framealpha=0.6)

    def append(self, epoch: int, loss: float):
        """追加一个新的 (epoch, loss) 数据点并重绘。"""
        self._epochs.append(epoch)
        self._losses.append(loss)
        self._line.set_data(self._epochs, self._losses)
        self._ax.relim()
        self._ax.autoscale_view()
        self._canvas.draw_idle()

    def clear(self):
        self._epochs.clear()
        self._losses.clear()
        self._line.set_data([], [])
        self._canvas.draw_idle()


# ======================================================================
# 推理结果对比图
# ======================================================================
class InferencePlotWidget(_BasePlot):
    """训练结束后一次性绘制 pred vs target。"""

    def __init__(self, parent=None):
        super().__init__("Inference: Pred vs Target", parent)
        ax = self._ax
        ax.set_xlabel("Time step")
        ax.set_ylabel("Amplitude")
        (self._line_pred,) = ax.plot([], [], color="#a6e3a1", linewidth=1.4,
                                     marker="o", markersize=3, label="pred")
        (self._line_tgt,)  = ax.plot([], [], color="#f38ba8", linewidth=1.4,
                                     linestyle="--", alpha=0.8, label="target")
        ax.legend(facecolor="#1e1e2e", labelcolor="#cdd6f4",
                  fontsize=8, framealpha=0.6)

    def update(self, ts: list, preds: list, targets: list):
        """用推理结果更新图表。"""
        t = np.array(ts)
        self._line_pred.set_data(t, preds)
        self._line_tgt.set_data(t, targets)
        self._ax.relim()
        self._ax.autoscale_view()
        self._canvas.draw_idle()

    def clear(self):
        self._line_pred.set_data([], [])
        self._line_tgt.set_data([], [])
        self._canvas.draw_idle()

