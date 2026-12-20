#include "gamecontroller.h"
#include <QClipboard>
#include <QFile>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QLineF>
#include <QPainterPath>
#include <QPointF>
#include <QRegularExpression>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {

// A replay shows the record's moves as they were played: no limit of its own ends it early.
constexpr unsigned int kReplayNoCaptureLimit = std::numeric_limits<unsigned int>::max();

int Index(SurakartaPosition p, unsigned int n) {
    return static_cast<int>(p.y * n + p.x);
}

}  // namespace

GameController::GameController(QObject* parent) : GameController(".", parent) {}

GameController::GameController(const QString& folder, QObject* parent)
    : QObject(parent), record_("client", folder), session_(new OnlineSession(folder, this)) {
    clock_.setInterval(1000);
    clock_.setTimerType(Qt::PreciseTimer);  // a local move's seconds are not cut short either
    connect(&clock_, &QTimer::timeout, this, &GameController::Tick);
    connect(session_, &OnlineSession::message, this, [this](bool sent, const NetworkData& d) {
        QString text = QString(sent ? "-> " : "<- ") + OpName(d.op);
        for (const QString& field : {d.data1, d.data2, d.data3})
            if (!field.isEmpty())
                text += " " + field;
        Note(text);
    });
    connect(session_, &OnlineSession::started, this, [this] {
        state_ = *session_->State();
        selected_ = -1;
        result_.clear();
        game_id_++;
        game_flipped_ = flipped();
        Clear();
        Note("Game against " + (session_->Opponent().isEmpty() ? QString("an unnamed player") : session_->Opponent()) +
             ", playing " + player2str(session_->Side()));
        StartClock();
        emit changed();
        Think();  // if "AI play" is on and we move first
    });
    connect(session_, &OnlineSession::moved, this, [this](const SurakartaMove& move, bool mine) {
        const SurakartaState before = *state_;
        state_ = *session_->State();
        const PieceColor taken = before.At(move.to);
        Show(move, taken == PieceColor::NONE ? -1 : static_cast<int>(taken), before);
        StartClock();
        emit changed();
        if (!mine)
            Think();
    });
    connect(session_, &OnlineSession::ended, this, [this](SurakartaEndReason reason, SurakartaPlayer winner) {
        state_ = *session_->State();
        Finish(reason, winner);
    });
    connect(session_, &OnlineSession::rejected, this, [this](const QString& reason) {
        session_->Leave();
        mode_ = Idle;
        clock_.stop();
        emit changed();
        emit notice("The server rejected the game" + (reason.isEmpty() ? QString(".") : ": " + reason));
    });
    connect(session_, &OnlineSession::failed, this, [this](const QString& error) {
        mode_ = Idle;
        clock_.stop();
        Note("Connection: " + error);
        emit changed();
        emit notice("Connection: " + error);
    });
}

GameController::~GameController() {
    if (mode_ == Online)
        session_->Leave();
}

QVariantList GameController::cells() const {
    QVariantList list;
    if (!state_)
        return list;
    const unsigned int n = state_->Size();
    for (unsigned int y = 0; y < n; y++)
        for (unsigned int x = 0; x < n; x++)
            list.append(static_cast<int>(state_->At({x, y})));
    return list;
}

QVariantList GameController::targets() const {
    QVariantList list;
    if (selected_ < 0 || !state_)
        return list;
    const unsigned int n = state_->Size();
    for (const SurakartaPosition& p : state_->Targets({selected_ % n, selected_ / n}))
        list.append(Index(p, n));
    return list;
}

bool GameController::flipped() const {
    if (mode_ == Replay)
        return game_flipped_;
    SurakartaPlayer ours = SurakartaPlayer::NONE;
    if (mode_ == Local && ai_side_ != SurakartaPlayer::NONE)
        ours = ReverseColor(ai_side_);
    else if (mode_ == Online)
        ours = session_->Side();
    return ours == SurakartaPlayer::BLACK;
}

QString GameController::turn() const {
    return state_ && !state_->Info().IsEnd() ? player2str(state_->Info().current_player_) : QString();
}

bool GameController::playing() const {
    if (mode_ == Local)
        return state_ && !state_->Info().IsEnd();
    if (mode_ == Online)
        return session_->InGame();
    return false;
}

QString GameController::status() const {
    switch (mode_) {
        case Idle:
            return "Choose a game";
        case Replay:
            return QString("Replay: move %1 of %2").arg(replay_step_).arg(replay_.size());
        case Local:
            if (!playing() || !state_)
                return "Game over";
            if (ai_side_ == SurakartaPlayer::NONE)
                return turn() + " to move";
            return state_->Info().current_player_ == ai_side_ ? "The AI's move (" + turn() + ")" : "Your move (" + turn() + ")";
        case Online:
            if (playing())
                return session_->MyTurn() ? "Your move (" + turn() + ")" : "The opponent's move";
            return result_.isEmpty() ? "Waiting for the opponent" : "Game over";
    }
    return {};
}

bool GameController::MyTurn() const {
    return mode_ == Local ? playing() : session_->MyTurn();
}

bool GameController::AiMoves() const {
    if (!MyTurn())
        return false;
    return ai_on_ || (mode_ == Local && state_ && state_->Info().current_player_ == ai_side_);
}

QString GameController::startLocal(int boardSize, int seconds, int maxNoCaptureRound, const QString& aiSide) {
    // Even sizes from 6 to 26: the loops need an even board; a column is one letter in the
    // protocol's squares, A to Z; and on 4 x 4 the opening fills every square while each loop meets
    // an own piece first, so nothing can move.
    if (boardSize < 6 || boardSize > 26 || boardSize % 2 != 0)
        return "The board size must be an even number from 6 to 26.";
    if (seconds <= 0 || maxNoCaptureRound <= 0)
        return "The countdown and the no-capture limit must be positive whole numbers.";
    if (!aiSide.isEmpty() && aiSide != "BLACK" && aiSide != "WHITE")
        return "The AI plays BLACK, WHITE, or no side.";
    ai_side_ = aiSide.isEmpty() ? SurakartaPlayer::NONE : aiSide == "BLACK" ? SurakartaPlayer::BLACK
                                                                            : SurakartaPlayer::WHITE;
    if (mode_ == Online)
        session_->Leave();
    mode_ = Local;
    seconds_ = static_cast<unsigned int>(seconds);
    max_round_ = static_cast<unsigned int>(maxNoCaptureRound);
    state_.emplace(boardSize, max_round_);
    game_flipped_ = flipped();
    ai_on_ = false;  // "AI play" is for the game it was turned on in
    selected_ = -1;
    result_.clear();
    game_id_++;
    Clear();
    if (!record_.Start())
        emit notice("Cannot write the game record: " + record_.FileName());
    Note(QString("Local game, %1 x %1, %2 s a move").arg(boardSize).arg(seconds) +
         (aiSide.isEmpty() ? QString() : ", the AI plays " + aiSide));
    StartClock();
    emit changed();
    Think();  // if the AI moves first
    return {};
}

QString GameController::startOnline(const QString& host, int port, const QString& name, const QString& color, const QString& room) {
    static const QRegularExpression valid_name("^[A-Za-z0-9_]+$");
    bool room_ok = false;
    const unsigned int room_number = room.toUInt(&room_ok);
    if (!valid_name.match(name).hasMatch())
        return "The user name may only have letters, digits and underscores.";
    if (!color.isEmpty() && color != "BLACK" && color != "WHITE")
        return "The colour is BLACK, WHITE, or empty to let the server choose.";
    if (!room_ok || room_number > 255)
        return "The room is a whole number from 0 to 255.";
    if (port <= 0 || port > 65535)
        return "The port is a whole number from 1 to 65535.";
    if (host.isEmpty())
        return "Enter the server's address.";
    mode_ = Online;
    seconds_ = kDefaultCountdown;  // online the protocol's: 6 x 6, 3 s, 40 moves
    state_.emplace();
    ai_on_ = false;
    selected_ = -1;
    result_.clear();
    game_id_++;
    Clear();
    clock_.stop();
    time_left_ = 0;
    emit clockChanged();
    Note("Connecting to " + host + ":" + QString::number(port));
    session_->Connect(host, static_cast<quint16>(port), name, color, room);
    emit changed();
    return {};
}

void GameController::clickSquare(int x, int y) {
    // Not while the AI is to move; a search still running after "Stop AI" does not count, as its
    // result will be dropped.
    if (!state_ || !MyTurn() || AiMoves())  // MyTurn(): in a game too
        return;
    const unsigned int n = state_->Size();
    if (x < 0 || y < 0 || x >= static_cast<int>(n) || y >= static_cast<int>(n))
        return;
    const SurakartaPosition square(x, y);
    const SurakartaPlayer player = state_->Info().current_player_;
    const int index = Index(square, n);
    if (state_->At(square) == player) {  // our piece: select it, or unselect it
        selected_ = selected_ == index ? -1 : index;
    } else if (selected_ >= 0) {
        const SurakartaPosition from(selected_ % n, selected_ / n);
        const auto targets = state_->Targets(from);
        selected_ = -1;
        if (std::find(targets.begin(), targets.end(), square) != targets.end()) {
            Play(SurakartaMove(from, square, player));
            return;
        }
    }
    emit changed();
}

void GameController::Play(const SurakartaMove& move) {
    selected_ = -1;
    if (mode_ == Online) {
        session_->Play(move);  // shown when the session reports it
        return;
    }
    if (!state_)
        return;
    SurakartaState& state = *state_;
    const SurakartaState before = state;
    record_.Add(PositionToString(move.from), PositionToString(move.to));
    const SurakartaMoveResponse response = state.Move(move);
    const PieceColor taken = before.At(move.to);
    if (response.IsLegal())
        Show(move, taken == PieceColor::NONE ? -1 : static_cast<int>(taken), before);
    if (response.IsEnd()) {
        Finish(response.end_reason_, response.winner_);
        return;
    }
    // The move's time starts once it has been seen (after any move still being animated).
    const auto until = std::chrono::duration_cast<std::chrono::milliseconds>(shown_at_ - std::chrono::steady_clock::now());
    StartClock(std::max(0, static_cast<int>(until.count())));
    emit changed();
    Think();  // if it is the AI's turn: at once, as online, without waiting for the animation
}

void GameController::Show(const SurakartaMove& move, int captured, const SurakartaState& before) {
    selected_ = -1;
    qreal length = 0;
    const QVariantList route = Route(before, move, length);
    // About 0.13 s a square at an even speed; short steps still visible, long captures not slow.
    // A move that waits for another's animation goes twice as fast, so that the board catches up.
    const auto now = std::chrono::steady_clock::now();
    int duration = std::clamp(static_cast<int>(300 + 130 * length), 350, 1600);
    if (shown_at_ > now)
        duration = std::max(200, duration / 2);
    shown_at_ = std::max(shown_at_, now) + std::chrono::milliseconds(duration);
    emit moved(Index(move.to, before.Size()), route, captured, duration, static_cast<int>(before.At(move.from)));
}

QVariantList GameController::Route(const SurakartaState& before, const SurakartaMove& move, qreal& length) const {
    // The on-screen path in square units. A step (diagonal ones included) is a straight line; a
    // capture follows its loop: straight between neighbours, a 3/4 circle around a corner where
    // the loop leaves the board.
    auto centre = [](SurakartaPosition p) { return QPointF(p.x, p.y); };
    const std::vector<SurakartaPosition> squares = before.CaptureRoute(move.from, move.to);
    if (squares.empty()) {
        length = QLineF(centre(move.from), centre(move.to)).length();
        return {centre(move.from), centre(move.to)};
    }
    const unsigned int n = before.Size();
    QPainterPath path(centre(squares.front()));
    for (std::size_t k = 1; k < squares.size(); k++) {
        const SurakartaPosition a = squares[k - 1], b = squares[k];
        const int dx = int(a.x) - int(b.x), dy = int(a.y) - int(b.y);
        if (dx * dx + dy * dy == 1) {  // neighbours on the loop's line
            path.lineTo(centre(b));
            continue;
        }
        const SurakartaPosition corner((a.x == 0 || b.x == 0) ? 0 : n - 1, (a.y == 0 || b.y == 0) ? 0 : n - 1);
        const QPointF c = centre(corner), pa = centre(a), pb = centre(b);
        const qreal r = QLineF(c, pa).length();
        const QRectF box(c.x() - r, c.y() - r, 2 * r, 2 * r);
        const qreal start = QLineF(c, pa).angle();  // Qt angles: degrees, counter-clockwise
        QPainterPath arc(pa);
        arc.arcTo(box, start, 270);
        const qreal sweep = QLineF(arc.currentPosition(), pb).length() < 0.01 ? 270 : -270;
        path.arcTo(box, start, sweep);
    }
    length = path.length();
    QVariantList points;
    const int samples = std::max(2, static_cast<int>(std::ceil(path.length() * 12)));
    for (int k = 0; k <= samples; k++)
        points.append(path.pointAtPercent(static_cast<qreal>(k) / samples));
    return points;
}

void GameController::Finish(SurakartaEndReason reason, SurakartaPlayer winner) {
    clock_.stop();
    if (!state_)
        return;
    SurakartaState& state = *state_;
    if (mode_ == Local) {
        if (!state.Info().IsEnd())
            state.End(reason, winner);
        record_.Finish(reason);
    }
    const SurakartaGameInfo& info = state.Info();
    int net = 0;
    if (info.winner_ == SurakartaPlayer::BLACK || info.winner_ == SurakartaPlayer::WHITE)
        net = static_cast<int>(state.Count(info.winner_)) - static_cast<int>(state.Count(ReverseColor(info.winner_)));
    result_ = "End reason: " + endReason2String(info.end_reason_) + "\n" +
              "Winner: " + (info.winner_ == SurakartaPlayer::NONE ? QString("DRAW") : player2str(info.winner_)) + "\n" +
              "Moves: " + QString::number(state.MovesPlayed()) + "\n" + "Net pieces: " + QString::number(net);
    // The course wants the settlement uploaded by hand after a match: in the messages and on
    // the clipboard.
    for (const QString& line : result_.split('\n'))
        Note(line);
    if (auto* clipboard = QGuiApplication::clipboard())
        clipboard->setText(result_);
    ai_on_ = false;
    selected_ = -1;  // nothing more to move
    emit changed();
    emit gameOver(result_);
}

void GameController::StartClock(int delay_ms) {
    time_left_ = static_cast<int>(seconds_);
    clock_.start(1000 + delay_ms);  // the first tick later; then every second (Tick)
    emit clockChanged();
}

void GameController::Tick() {
    clock_.setInterval(1000);
    if (time_left_ > 0)
        time_left_--;
    emit clockChanged();
    if (time_left_ == 0) {
        clock_.stop();
        if (mode_ == Local && playing() && state_)  // online the server keeps time
            Finish(SurakartaEndReason::TIMEOUT, ReverseColor(state_->Info().current_player_));
    }
}

void GameController::setAi(bool on) {
    ai_on_ = on;
    selected_ = -1;
    emit changed();
    if (on)
        Think();
}

void GameController::Think() {
    // The search runs on a worker thread with a copy of the game.
    if (thinking_ || !AiMoves() || !state_)
        return;
    const SurakartaState state = *state_;
    thinking_ = true;
    agent_->time_budget_ = std::chrono::milliseconds(think_ms_ >= 0 ? think_ms_ : mode_ == Online ? kOnlineThinkMs
                                                                                                  : kLocalThinkMs);
    const quint64 id = game_id_;
    auto* watcher = new QFutureWatcher<SurakartaMove>(this);
    connect(watcher, &QFutureWatcher<SurakartaMove>::finished, this, [this, watcher, id, state] {
        watcher->deleteLater();
        thinking_ = false;
        // Meanwhile the game may have moved on (a new game, the AI turned off): then drop it, and
        // think afresh if the AI is to move now (a new game started while this search ran).
        if (id != game_id_ || !AiMoves() || state_->Info().num_round_ != state.Info().num_round_) {
            emit changed();
            Think();
            return;
        }
        Play(watcher->result());
    });
    watcher->setFuture(QtConcurrent::run([agent = agent_, state] { return agent->CalculateMove(state); }));
    emit changed();
}

void GameController::resign() {
    if (!playing())
        return;
    if (mode_ == Online) {
        if (!session_->MyTurn()) {
            emit notice("You can resign in your own turn.");  // the server ignores it otherwise
            return;
        }
        session_->Resign();
        return;
    }
    if (!state_)
        return;
    // Against the AI the player resigns, whoever is to move; between two players, the one to move.
    const SurakartaPlayer loser = ai_side_ != SurakartaPlayer::NONE ? ReverseColor(ai_side_) : state_->Info().current_player_;
    Finish(SurakartaEndReason::RESIGN, ReverseColor(loser));
}

void GameController::playAgain() {
    if (mode_ == Local && state_) {
        const QString ai = ai_side_ == SurakartaPlayer::NONE ? QString() : player2str(ai_side_);
        startLocal(static_cast<int>(state_->Size()), static_cast<int>(seconds_), static_cast<int>(max_round_), ai);
    } else if (mode_ == Online && !session_->InGame()) {
        result_.clear();
        Note("Waiting for the opponent");
        session_->Ready();
        emit changed();
    }
}

void GameController::leave() {
    if (mode_ == Online)
        session_->Leave();
    if (mode_ == Local && playing())
        record_.Close();
    game_id_++;
    Clear();
    ai_on_ = false;
    mode_ = Idle;
    clock_.stop();
    time_left_ = 0;
    emit clockChanged();
    selected_ = -1;
    emit changed();
}

bool GameController::startReplay() {
    if (playing()) {
        emit notice("Finish the game first.");
        return false;
    }
    QFile file(record_.FileName());
    if (!file.open(QIODevice::ReadOnly)) {
        emit notice("Cannot open the game record: " + record_.FileName());
        return false;
    }
    std::vector<SurakartaMove> moves = RecordMoves(QString::fromUtf8(file.readAll()));
    if (moves.empty()) {
        emit notice("The game record has no moves.");
        return false;
    }
    // A record does not say its board's size: the last game's here if the moves fit on it (most
    // likely its own record), otherwise the smallest even size they fit on, 6 at least. Squares
    // beyond 26 x 26 (an opponent's illegal move, recorded as sent) are left out: that move is
    // replayed as illegal, not as a board too big to make.
    unsigned int needed = 0;
    for (const SurakartaMove& m : moves)
        for (const SurakartaPosition& p : {m.from, m.to})
            if (p.x < 26 && p.y < 26)
                needed = std::max({needed, p.x + 1, p.y + 1});
    unsigned int n = std::max(kDefaultBoardSize, needed + needed % 2);
    if (state_ && state_->Size() >= needed)
        n = state_->Size();
    if (mode_ == Online)
        session_->Leave();
    mode_ = Replay;
    game_id_++;
    clock_.stop();
    time_left_ = 0;
    emit clockChanged();
    replay_ = std::move(moves);
    state_.emplace(n, kReplayNoCaptureLimit);
    replay_step_ = 0;
    replayGo(0);
    return true;
}

void GameController::replayGo(int n) {
    if (mode_ != Replay || !state_)
        return;
    const std::size_t target = static_cast<std::size_t>(std::clamp(n, 0, static_cast<int>(replay_.size())));
    // Set the board up again and play the first moves: always right, even across captures.
    SurakartaState state(state_->Size(), kReplayNoCaptureLimit);
    for (std::size_t k = 0; k + 1 < target; k++)
        state.Move(replay_[k]);
    bool animated = false;
    if (target > 0) {
        const SurakartaState before = state;
        const bool legal = state.Move(replay_[target - 1]).IsLegal();
        // One legal step forward is animated, unless the step before is still being shown: then
        // straight there, so that a held key or a dragged slider never leaves the board behind.
        if (legal && target == replay_step_ + 1 && shown_at_ <= std::chrono::steady_clock::now()) {
            const PieceColor taken = before.At(replay_[target - 1].to);
            state_ = state;
            Show(replay_[target - 1], taken == PieceColor::NONE ? -1 : static_cast<int>(taken), before);
            animated = true;
        }
    }
    if (!animated)
        Clear();
    state_ = state;
    replay_step_ = target;
    emit changed();
}

void GameController::Clear() {
    shown_at_ = {};
    emit cleared();
}

void GameController::Note(const QString& text) {
    if (messages_.rowCount() >= 300)
        messages_.removeRows(0, 1);
    const int row = messages_.rowCount();
    messages_.insertRows(row, 1);
    messages_.setData(messages_.index(row), text);
}
