#include <QApplication>
#include <QWidget>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setStyle("Fusion");
    QWidget w;
    w.setWindowTitle("MaNGOS 5.4.8 Patcher");
    w.show();
    return app.exec();
}
