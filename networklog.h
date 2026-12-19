#ifndef NETWORKLOG_H
#define NETWORKLOG_H

#include <QFile>
#include "NetworkLibrary/networkdata.h"

/// The network log the course asks for, one line per message:
/// Beijing time, move number, SEND or RECV, the peer's IP, the op and its three data fields.
/// Lines go to <folder>/log/<role>/Team_7.log (appended) and to standard output.
class NetworkLog {
   public:
    explicit NetworkLog(const QString& role, const QString& folder = ".");
    void Message(unsigned int step, bool sent, const QString& peer, const NetworkData& data);
    /// Anything else worth knowing when something goes wrong.
    void Note(const QString& text);

   private:
    void Line(const QString& text);
    QFile file_;
};

QString OpName(OPCODE op);

#endif  // NETWORKLOG_H
