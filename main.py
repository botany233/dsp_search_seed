import sys
import os

def main():
    from logger import install_exception_hooks

    install_exception_hooks()

    from GUI.MainWindow import MainWindow
    from PySide6.QtWidgets import QApplication
    from PySide6.QtCore import Qt
    from config import cfg
    from CApi import do_init_c

    do_init_c()
    language_scale_factor = 0.84 if cfg.config.language == "en_US" else 1.0
    os.environ["QT_SCALE_FACTOR"] = str(cfg.config.ui_scale_factor * language_scale_factor)
        # os.environ["QT_ENABLE_HIGHDPI_SCALING"] = "1"

    app = QApplication(sys.argv)

    app.setAttribute(Qt.AA_DontCreateNativeWidgetSiblings)

    window = MainWindow(language_scale_factor=language_scale_factor)
    window.show()
    sys.exit(app.exec())

if __name__ == "__main__":
    os.chdir(
        os.path.dirname(sys.executable)
        if getattr(sys, "frozen", False)
        else os.path.dirname(os.path.abspath(__file__))
    )
    main()
