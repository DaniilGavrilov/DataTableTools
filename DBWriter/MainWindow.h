#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class Server;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void on_startBtn_clicked();
    void on_stopBtn_clicked();
    void on_checkDbBtn_clicked();
    /**
     * @brief Добавление сообщения в лог
     * @param msg Текст сообщения
     * @param isError true - сообщение об ошибке, false - информационное
     */
    void appendLog(const QString &msg, bool isError = false);

private:
    Ui::MainWindow *ui;
    Server *m_server;
};

#endif // MAINWINDOW_H