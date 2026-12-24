// SPDX-FileCopyrightText: 2026 Keshav Bhatt (Ktechpit)
// SPDX-License-Identifier: LicenseRef-Ktechpit-Licensing-Module

#pragma once

#include <QDate>
#include <QObject>
#include <QString>
#include <QUrl>

#include <memory>
#include <optional>

class AccountLicenseManager;

namespace olivia::services {

/// Whether this copy belongs to a supporter. Everything works for everyone; a supporter gets a
/// star on Olivia's mark and no reminder. The last answer is kept, and stands while there is no
/// connection.
class Supporter : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Supporter)

public:
    enum class Answer
    {
        Yes,
        No,
        Unreachable,
    };
    Q_ENUM(Answer)

    explicit Supporter(QObject* parent = nullptr);
    ~Supporter() override;

    /// Reads the Account ID, or makes one, and the last answer. With `online` it asks again when
    /// that is due, about once a week.
    void start(bool online);
    /// Asks now; answered() follows.
    void check();
    [[nodiscard]] bool isChecking() const { return m_checking; }

    [[nodiscard]] bool isSupporter() const { return m_supporter; }
    /// Through the Ktechpit Pass, not for Olivia alone.
    [[nodiscard]] bool isByPass() const { return m_byPass; }
    /// For life, not until a day.
    [[nodiscard]] bool isForLife() const { return m_forLife; }
    /// The day this copy learned of it.
    [[nodiscard]] QDate since() const { return m_since; }

    [[nodiscard]] QString accountId() const { return m_accountId; }
    /// `source` says which screen the person comes from.
    [[nodiscard]] QUrl checkoutUrl(const QString& source) const;
    [[nodiscard]] QUrl purchasesUrl() const;
    [[nodiscard]] QUrl passUrl() const;

    /// Stands in for the server, for tests and pictures of the screens.
    void pretend(bool supporter, std::optional<Answer> answer = {});

Q_SIGNALS:
    void changed();
    void answered(olivia::services::Supporter::Answer answer);

private:
    void take(bool supporter, const QString& type);

    std::unique_ptr<AccountLicenseManager> m_manager;
    std::optional<Answer> m_pretended;
    QString m_accountId;
    QDate m_since;
    bool m_supporter = false;
    bool m_byPass = false;
    bool m_forLife = false;
    bool m_checking = false;
};

} // namespace olivia::services
