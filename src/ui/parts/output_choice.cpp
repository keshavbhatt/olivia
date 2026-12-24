#include "ui/parts/output_choice.h"

#include "core/settings/settings.h"
#include "services/player/player.h"

#include <QComboBox>
#include <QCoreApplication>

using namespace Qt::StringLiterals;

namespace olivia::ui {

void offerOutputs(QComboBox* list, const services::Player& player, core::Settings& settings)
{
    list->setObjectName(u"soundOutput"_s);
    const auto fill = [list, &player, &settings] {
        list->clear();
        list->addItem(QCoreApplication::translate("olivia::ui::VolumeMenu", "As the desktop says"),
                      QString());
        const QList<services::Output> outputs = player.outputs();
        for (const services::Output& output : outputs) {
            list->addItem(output.name, output.id);
        }
        list->setCurrentIndex(qMax(0, list->findData(settings.output())));
    };
    QObject::connect(&player, &services::Player::outputsChanged, list, fill);
    QObject::connect(&settings, &core::Settings::soundChanged, list, fill);
    QObject::connect(list, &QComboBox::activated, &settings,
                     [list, &settings] { settings.setOutput(list->currentData().toString()); });
    fill();
}

} // namespace olivia::ui
