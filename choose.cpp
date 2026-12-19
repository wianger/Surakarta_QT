#include "choose.h"
#include "ui_choose.h"
#include "login.h"
#include "mainwindow.h"
#include "settings.h"

Choose::Choose(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::Choose)
{
    ui->setupUi(this);
}

Choose::~Choose()
{
    delete ui;
}

void Choose::on_Local_clicked()
{
    accept();
    Settings settings(kDefaultBoardSize, kDefaultCountdown, kDefaultMaxNoCaptureRound);
    if (!settings.exec())
        return;
    auto *w = new MainWindow(settings.boardsize, settings.countdown, settings.round);
    w->setAttribute(Qt::WA_DeleteOnClose);
    w->show();
}


void Choose::on_Net_clicked()
{
    accept();
    auto *login = new Login;
    login->setAttribute(Qt::WA_DeleteOnClose);
    login->show();
}

