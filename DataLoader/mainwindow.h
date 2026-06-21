#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QByteArray>
#include <QStringList>
#include <QList>
#include <QLocalSocket>
#include "messageprotocol.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void on_connectBtn_clicked();
    void on_refreshTablesBtn_clicked();
    void on_exportBtn_clicked();
    void on_loadFileBtn_clicked();
    void on_saveBtn_clicked();

    void onConnected();
    void onDisconnected();
    /**
     * @brief Слот вызывается при получении данных от сервера
     */
    void onReadyRead();
    void onError(QLocalSocket::LocalSocketError error);

private:
    Ui::MainWindow *ui;
    QLocalSocket *m_socket;
    QByteArray m_buffer;
    QString m_currentCsvData;
    QStringList m_tableList;

    void connectToServer(const QString &host, quint16 port);
    void disconnectFromServer();
    void requestTableList();
    void exportTable(const QString &tableName);
    void loadCsvToDb(const QString &tableName, const QStringList &columns,
                     const QList<QStringList> &rows);
    void saveCsvToFile(const QString &fileName);
    void setConnectedState(bool state);
    void sendMessage(MessageType type, const QByteArray &data);
    /**
 * @brief Обработка ответа от сервера в зависимости от типа сообщения
 * @param type Тип сообщения из перечисления MessageType
 * @param obj JSON объект с данными ответа
 */
    void processResponse(MessageType type, const QJsonObject &obj);
    void displayCsvInTable(const QString &csvContent);
    void clearCsvData();
    void showError(const QString &message);
    void showSuccess(const QString &message);
    void showWarning(const QString &message);
};

#endif // MAINWINDOW_H