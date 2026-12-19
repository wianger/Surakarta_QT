#include "mainwindow.h"
#include <QClipboard>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include "ui_mainwindow.h"

MainWindow::MainWindow(unsigned int boardsize, unsigned int countdown, unsigned int round, QWidget* parent)
    : QMainWindow(parent), ui(new Ui::MainWindow), restTime(countdown), board_size_(boardsize), countdown_(countdown), max_no_capture_round_(round), timer(new QTimer(this)), _play(new QTimer(this)), _ai(new QTimer(this)), socket(new NetworkSocket(new QTcpSocket(this), this)) {
    ui->setupUi(this);
    newGame();
    connect(timer, &QTimer::timeout, this, &MainWindow::updateCountdown);
    connect(_play, &QTimer::timeout, this, &MainWindow::play);
    connect(_ai, &QTimer::timeout, this, &MainWindow::aiMove);
    ui->label_2->setText("Time left: " + QString::number(restTime) + " s");
    connect(socket->base(), &QTcpSocket::connected, this, &MainWindow::connected_successfully);
    connect(socket, &NetworkSocket::receive, this, &MainWindow::receiveMessage);
    connect(ui->send_msg, &QPushButton::clicked, this, &MainWindow::onSendMsgClicked);
    if (!is_net)
        timer->start(1000);
}

void MainWindow::Move(SurakartaMove move, bool mine) {
    if (!file_open) {
        file_open = true;  // a new game: start the record afresh
        if (!record_.Start())
            QMessageBox::warning(this, "Record", "Cannot write the game record: " + QFileInfo(record_.FileName()).absoluteFilePath());
    }
    NetworkData data = NetworkData(OPCODE::MOVE_OP, PositionToString(move.from), PositionToString(move.to), "");
    record_.Add(data.data1, data.data2);
    if (is_net && mine)  // the opponent's moves come from the server: not sent back
        sendMessage(data.op, data.data1, data.data2, "");
    game->Move(move);
    restTime = countdown_;
    ui->label_2->setText("Time left: " + QString::number(restTime) + " s");
    timer->start(1000);
    updatePlayerInfo();
}

void MainWindow::SetNetInfo(const QString& username, const QString& player, const QString& room, const QString& port, const QString& ip) {
    _username = username;
    _room = room;
    _port = port.toInt();
    game->player = player;
    _ip = ip;
}

void MainWindow::aiMove() {
    // Online only in our own turn; the search runs on a worker thread with a copy of the game.
    if (thinking_ || game->IsEnd() || (is_net && player2str(game->Info().current_player_) != game->player))
        return;
    thinking_ = true;
    agent_->time_budget_ = std::chrono::milliseconds(think_ms_);
    const SurakartaState state = game->State();
    const quint64 id = game_id_;
    auto* watcher = new QFutureWatcher<SurakartaMove>(this);
    connect(watcher, &QFutureWatcher<SurakartaMove>::finished, this, [this, watcher, id, state] {
        watcher->deleteLater();
        thinking_ = false;
        // Meanwhile the game may have moved on (a new game, a replay, a move by hand): then drop it.
        if (id != game_id_ || game->IsEnd() || game->Info().num_round_ != state.Info().num_round_)
            return;
        Move(watcher->result());
        if (!is_net && game->IsEnd())
            gameOver(game->Info().end_reason_, game->Info().winner_);
    });
    watcher->setFuture(QtConcurrent::run([agent = agent_, state] { return agent->CalculateMove(state); }));
}

int MainWindow::netPieces() const {
    const SurakartaPlayer winner = game->Info().winner_;
    if (winner != SurakartaPlayer::BLACK && winner != SurakartaPlayer::WHITE)
        return 0;
    return int(game->State().Count(winner)) - int(game->State().Count(ReverseColor(winner)));
}

void MainWindow::finishRecord(SurakartaEndReason reason) {
    if (!file_open) {  // over before any move (a first-move timeout): the record is just "T#"
        file_open = true;
        record_.Start();
    }
    record_.Finish(reason);
}

void MainWindow::updatePlayerInfo() {
    ui->label->setText("Turn: " + player2str(game->Info().current_player_));
}

void MainWindow::updateCountdown() {
    if (restTime > 0) {
        restTime--;
        ui->label_2->setText("Time left: " + QString::number(restTime) + " s");
        update();
    } else {
        timer->stop();
        if (!is_net)  // online, the server keeps time and sends END_OP
            gameOver(SurakartaEndReason::TIMEOUT, ReverseColor(game->Info().current_player_));
    }
}

void MainWindow::gameOver(SurakartaEndReason reason, SurakartaPlayer winner) {
    game->End(reason, winner);
    finishRecord(reason);
    endGame();
}

void MainWindow::endGame() {
    is_ai = false;
    _ai->stop();
    const SurakartaGameInfo& info = game->Info();
    const QString winner = info.winner_ == SurakartaPlayer::NONE ? QString("DRAW") : player2str(info.winner_);
    const QString endMessage = "End reason: " + endReason2String(info.end_reason_) + "\n" + "Winner: " + winner + "\n" + "Moves: " + QString::number(game->State().MovesPlayed()) + "\n" + "Net pieces: " + QString::number(netPieces()) + "\n";
    // The course wants the settlement uploaded by hand after a match: keep it in the message
    // panel and on the clipboard.
    ui->receive_edit->append(endMessage);
    QGuiApplication::clipboard()->setText(endMessage);
    timer->stop();
    record_.Close();
    QMessageBox::StandardButton result = QMessageBox::information(this, "Game over", endMessage);
    if (result == QMessageBox::Ok) {
        QMessageBox::StandardButton reply;
        reply = QMessageBox::question(this, "Game over", "Play another game?", QMessageBox::Yes | QMessageBox::No);
        if (reply == QMessageBox::Yes)
            restartGame();
        else if (is_net)
            disconnectFromServer();
        else
            close();
    }
}

void MainWindow::newGame() {
    // A fresh board widget and game; the board's signals belong to the new widget.
    game = new SurakartaGame(ui->centralwidget, board_size_, max_no_capture_round_);
    game->board_->setGeometry(0, 0, kSceneSize + 10, kSceneSize + 10);
    game->board_->show();
    game->StartGame();
    game_id_++;
    connect(game->board_.get(), &SurakartaBoard::promt, this, &MainWindow::onPromptClicked);
    connect(game->board_.get(), &SurakartaBoard::cancle, this, &MainWindow::canclePrompt);
    connect(game->board_.get(), &SurakartaBoard::move, this, &MainWindow::onMoveClicked);
    updatePlayerInfo();
}

void MainWindow::restartGame() {
    if (!is_net) {  // locally, the board size and limits may change between games
        Settings dialog(board_size_, countdown_, max_no_capture_round_);
        if (!dialog.exec())
            return;
        board_size_ = dialog.boardsize;
        countdown_ = dialog.countdown;
        max_no_capture_round_ = dialog.round;
    }
    const QString player = game->player;  // the colour chosen at login, online
    game->board_->setParent(nullptr);
    delete game;
    newGame();  // the window's widgets and their connections stay as they are
    game->player = player;
    step = 0;
    replay_.clear();
    file_open = false;
    restTime = countdown_;
    ui->label_2->setText("Time left: " + QString::number(restTime) + " s");
    if (is_net)
        connected_successfully();  // READY_OP again: the protocol's way to ask for another game
    else
        timer->start(1000);
    update();
}

void MainWindow::connectToServer() {
    socket->hello(_ip, _port);
    this->socket->base()->waitForConnected(2000);
}

void MainWindow::connected_successfully() {
    sendMessage(OPCODE::READY_OP, _username, game->player, _room);
}

void MainWindow::disconnectFromServer() {
    sendMessage(OPCODE::LEAVE_OP, game->player, "", "");
    socket->bye();
}

void MainWindow::sendMessage(OPCODE s, const QString& u, const QString& message1, const QString& message2) {
    ui->receive_edit->append(QString::number(static_cast<int>(s)) + " " + u + " " + message1 + " " + message2);
    const NetworkData data(s, u, message1, message2);
    log_.Message(game->Info().num_round_, true, socket->base()->peerAddress().toString(), data);
    socket->send(data);
    ui->send_edit->clear();
}

void MainWindow::receiveMessage(const NetworkData& data) {
    ui->receive_edit->append(QString::number(static_cast<int>(data.op)) + " " + data.data1 + " " + data.data2 + " " + data.data3);
    log_.Message(game->Info().num_round_, false, socket->base()->peerAddress().toString(), data);
    if (data.op == OPCODE::READY_OP) {
        game->player = data.data2;  // our colour, as the server decided
        if (game->player == "BLACK") {
            timer->start(1000);
            if (is_ai)
                aiMove();
        }
    } else if (data.op == OPCODE::MOVE_OP) {
        SurakartaPosition from = StringToPosition(data.data1);
        SurakartaPosition to = StringToPosition(data.data2);
        SurakartaMove move = SurakartaMove(from, to, game->Info().current_player_);
        Move(move, false);
        if (is_ai && data.data3 != "998244353")  // 998244353: END_OP follows
            aiMove();
    } else if (data.op == OPCODE::END_OP)  // the server's verdict, as numbers
        gameOver(static_cast<SurakartaEndReason>(data.data2.toInt()), static_cast<SurakartaPlayer>(data.data3.toInt()));
    else if (data.op == OPCODE::REJECT_OP) {
        QMessageBox::warning(this, "Online game", "The server rejected the game" + (data.data2.isEmpty() ? QString(".") : ": " + data.data2));
        disconnectFromServer();
    }
}

void MainWindow::onSendMsgClicked() {
    const QString message = ui->send_edit->text();
    if (message.isEmpty())
        return;
    if (!is_net) {
        QMessageBox::information(this, "Chat", "Chat is only for online games.");
        return;
    }
    // The protocol forbids spaces, other separators and Chinese in any data field.
    for (const QChar c : message)
        if (c.isSpace() || c.unicode() > 127) {
            QMessageBox::information(this, "Chat", "Messages may only have ASCII letters, digits and symbols, without spaces (the protocol).");
            return;
        }
    sendMessage(OPCODE::CHAT_OP, _username, message, "");
}

MainWindow::~MainWindow() {
    // The board widget is owned by the game (shared_ptr) but is also a child of the central
    // widget, which Qt deletes after this body: take it out first so it is deleted once.
    game->board_->setParent(nullptr);
    delete game;
    delete ui;
    // timer and socket are children of the window
}

void MainWindow::onPromptClicked() {
    if (game->board_->selected_num == 1) {
        for (const SurakartaPosition& p : game->State().Targets(game->board_->from))
            (*game->board_)[p.x][p.y]->SetHighlight(SurakartaPiece::Highlight::TARGET);
        game->board_->scene->update();
    }
}

void MainWindow::canclePrompt() {
    game->ClearHighlights();
    game->board_->scene->update();
}

void MainWindow::play() {
    if (replay_.isEmpty() || step < replay_.size())
        on_next_clicked();
    else
        on_reappear_clicked();  // the end of the record: pause
}

void MainWindow::on_ai_clicked() {
    if (is_ai) {
        is_ai = false;
        ui->ai->setText("AI play");
        _ai->stop();
    } else {
        is_ai = true;
        ui->ai->setText("Stop AI");
        if (!is_net)
            _ai->start(1000);
        else
            aiMove();  // turned on in our own turn: play it now
    }
}

void MainWindow::on_resigne_clicked() {
    if (is_net)
        sendMessage(OPCODE::RESIGN_OP, "", "", "");
    else {
        gameOver(SurakartaEndReason::RESIGN, ReverseColor(game->Info().current_player_));
    }
}

void MainWindow::on_reappear_clicked() {
    if (!is_appear) {
        ui->reappear->setText("Pause");
        is_appear = true;
        _play->start(1000);
    } else {
        ui->reappear->setText("Play");
        is_appear = false;
        _play->stop();
    }
}

bool MainWindow::loadRecord() {
    QFile record(record_.FileName());
    if (!record.open(QIODevice::ReadOnly)) {
        QMessageBox::information(this, "Replay", "Cannot open the game record: " + record.fileName());
        return false;
    }
    replay_.clear();
    for (const QString& token : QString::fromUtf8(record.readAll()).split(' ', Qt::SkipEmptyParts))
        if (token.contains('-'))  // "A1-B2"; the closing "S#" is not a move
            replay_.append(token);
    if (replay_.isEmpty()) {
        QMessageBox::information(this, "Replay", "The game record has no moves.");
        return false;
    }
    return true;
}

SurakartaMove MainWindow::replayMove(qsizetype k) const {
    const QStringList ends = replay_[k].split('-');
    return SurakartaMove(StringToPosition(ends[0]), StringToPosition(ends[1]),
                         k % 2 ? SurakartaPlayer::WHITE : SurakartaPlayer::BLACK);
}

void MainWindow::showStep(qsizetype n, bool animate_last) {
    // Set the board up again and play the first n moves: always right, even across captures.
    const QString player = game->player;
    game->board_->setParent(nullptr);
    delete game;
    newGame();
    game->player = player;
    timer->stop();
    for (qsizetype k = 0; k < n; k++) {
        game->Move(replayMove(k));
        if (!(animate_last && k == n - 1))
            game->FinishAnimation();
    }
    step = n;
    updatePlayerInfo();
}

void MainWindow::on_next_clicked() {
    if (replay_.isEmpty()) {  // the first step of a replay starts from the opening position
        if (loadRecord())
            showStep(1, true);
        return;
    }
    if (step >= replay_.size())
        return;
    game->Move(replayMove(step));
    step++;
    updatePlayerInfo();
}

void MainWindow::on_back_clicked() {
    if (!replay_.isEmpty() && step > 0)
        showStep(step - 1, false);
}

void MainWindow::on_jump_clicked() {
    if (replay_.isEmpty() && !loadRecord())
        return;
    showStep(std::clamp<qsizetype>(ui->lineEdit->text().toLongLong(), 0, replay_.size()), false);
}

void MainWindow::onMoveClicked() {
    SurakartaBoard& board = *game->board_;
    SurakartaMove move = SurakartaMove(board.from, board.to, game->Info().current_player_);
    if (is_net && player2str(game->Info().current_player_) != game->player) {
        // Online, only our own pieces in our own turn: drop the selection.
        for (const SurakartaPosition& p : {board.from, board.to})
            board[p.x][p.y]->setSelect(false);
        board.selected_num = 0;
        game->ClearHighlights();
        return;
    }
    if (board.selected_num == 2) {
        Move(move);
    }
    if (!is_net && game->Info().IsEnd())
        gameOver(game->Info().end_reason_, game->Info().winner_);
}
