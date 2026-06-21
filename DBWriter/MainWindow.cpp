#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "server.h"
#include "databasemanager.h"
#include <QMessageBox>
#include <QDateTime>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_server(nullptr)
{
    ui->setupUi(this);

    connect(ui->startBtn, &QPushButton::clicked, this, &MainWindow::on_startBtn_clicked);
    connect(ui->stopBtn, &QPushButton::clicked, this, &MainWindow::on_stopBtn_clicked);
    connect(ui->checkDbBtn, &QPushButton::clicked, this, &MainWindow::on_checkDbBtn_clicked);

    appendLog("Инициализация базы данных...");

    if (!DatabaseManager::instance().init("localhost", 5432, "testdb", "postgres", "")) {
        appendLog("ОШИБКА: Не удалось инициализировать подключение к базе данных", true);
        appendLog("Проверьте настройки подключения и доступность PostgreSQL", true);
    } else {
        appendLog("Подключение к базе данных успешно установлено");

        if (DatabaseManager::instance().testConnection()) {
            appendLog("Тестовый запрос к базе данных выполнен успешно");
        } else {
            appendLog("ПРЕДУПРЕЖДЕНИЕ: База данных открыта, но тестовый запрос не выполнен", true);
        }
    }

    ui->stopBtn->setEnabled(false);
}

MainWindow::~MainWindow()
{
    if (m_server) {
        m_server->stop();
        delete m_server;
    }
    delete ui;
}

void MainWindow::on_startBtn_clicked()
{
    quint16 port = ui->portEdit->text().toUShort();
    if (port == 0) port = 50000;

    if (m_server) {
        delete m_server;
    }

    m_server = new Server(this);

    // Подключаем сигнал логирования от сервера к слоту appendLog
    connect(m_server, &Server::logMessage, this, &MainWindow::appendLog);

    if (m_server->start(port)) {
        ui->statusLabel->setText("Сервер запущен");
        ui->statusLabel->setStyleSheet("color: green; font-weight: bold;");
        ui->startBtn->setEnabled(false);
        ui->stopBtn->setEnabled(true);
    } else {
        appendLog("Ошибка запуска сервера", true);
        delete m_server;
        m_server = nullptr;
    }
}

void MainWindow::on_stopBtn_clicked()
{
    if (m_server) {
        m_server->stop();
        delete m_server;
        m_server = nullptr;
    }

    ui->statusLabel->setText("Сервер остановлен");
    ui->statusLabel->setStyleSheet("color: red; font-weight: bold;");
    ui->startBtn->setEnabled(true);
    ui->stopBtn->setEnabled(false);
}

void MainWindow::on_checkDbBtn_clicked()
{
    appendLog("Проверка подключения к базе данных...");

    if (DatabaseManager::instance().testConnection()) {
        QMessageBox::information(this, "Успешно", "Подключение к базе данных успешно");
        appendLog("Проверка подключения к БД: успешно");
    } else {
        QMessageBox::critical(this, "Ошибка",
                              "Ошибка подключения к базе данных.\n\n"
                              "Возможные причины:\n"
                              "PostgreSQL не запущен\n"
                              "Неверные параметры подключения\n"
                              "Отсутствует драйвер QPSQL\n"
                              "База данных не существует");
        appendLog("Проверка подключения к БД: ошибка", true);
    }
}

void MainWindow::appendLog(const QString &msg, bool isError)
{
    QString timestamp = QDateTime::currentDateTime().toString("hh:mm:ss");
    QString formatted = isError ? QString("[%1] ОШИБКА: %2").arg(timestamp, msg)
                                : QString("[%1] ИНФО: %2").arg(timestamp, msg);
    ui->logEdit->append(formatted);
}