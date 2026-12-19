#include "login.h"
#include "ui_login.h"
#include <QMessageBox>
#include <QRegularExpression>
#include "mainwindow.h"

Login::Login(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::Login)
{
    ui->setupUi(this);
}

Login::~Login()
{
    delete ui;
}

void Login::on_Confirm_clicked()
{
    static const QRegularExpression name("^[A-Za-z0-9_]+$");
    const QString user = ui->UsernameEdit->text(), player = ui->PlayerEdit->text(), room = ui->RoomEdit->text(),
                  port = ui->PortEdit->text(), ip = ui->IPEdit->text();
    bool room_ok = false, port_ok = false;
    const unsigned int room_number = room.toUInt(&room_ok), port_number = port.toUInt(&port_ok);
    QString problem;
    if (!name.match(user).hasMatch())
        problem = "用户名只能用英文字母、数字和下划线";
    else if (!player.isEmpty() && player != "BLACK" && player != "WHITE")
        problem = "颜色填 BLACK、WHITE，或留空让服务端分配";
    else if (!room_ok || room_number > 255)
        problem = "房间号是 0 到 255 的整数";
    else if (!port_ok || port_number == 0 || port_number > 65535)
        problem = "端口是 1 到 65535 的整数";
    else if (ip.isEmpty())
        problem = "请填服务端地址";
    if (!problem.isEmpty()) {
        QMessageBox::information(this, "Fail", problem);
        return;
    }
    accept();
    // Online games use the protocol's board, time and limit: no settings to choose.
    auto *w = new MainWindow;
    w->setAttribute(Qt::WA_DeleteOnClose);
    w->SetNetInfo(user, player, room, port, ip);
    w->SetNet(true);
    w->connectToServer();
    w->show();
}
