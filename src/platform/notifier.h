#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <memory>
#include <utility>

namespace olivia::platform {

/// One message of the desktop at a time: a new one takes the place of the one before.
class Notifier : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Notifier)

public:
    struct Message
    {
        QString title{};
        QString text{};
        /// A picture file; may be empty.
        QString picture{};
        /// Name and words of each button.
        QList<std::pair<QString, QString>> buttons{};
    };

    explicit Notifier(QObject* parent = nullptr);
    ~Notifier() override;

    void show(const Message& message);
    /// Takes the message away again.
    void clear();

Q_SIGNALS:
    /// The name of the button, or "default" for the message itself.
    void chosen(const QString& button);

private Q_SLOTS:
    void onAction(uint id, const QString& button);
    void onClosed(uint id, uint reason);
    void onPortalAction(const QString& id, const QString& button, const QVariantList& parameters);

private:
    void showByPortal(const Message& message);

    /// The message in sight; 0 for none.
    uint m_id = 0;
};

} // namespace olivia::platform
