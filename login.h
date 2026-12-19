#ifndef LOGIN_H
#define LOGIN_H

#include <QDialog>

namespace Ui {
class Login;
}

/// Server address, user name, colour and room for an online game, checked as the protocol asks.
class Login : public QDialog {
    Q_OBJECT

   public:
    explicit Login(QWidget* parent = nullptr);
    ~Login() override;

   private slots:
    void on_Confirm_clicked();

   private:
    Ui::Login* ui;
};

#endif  // LOGIN_H
