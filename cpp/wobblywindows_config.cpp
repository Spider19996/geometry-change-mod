/*
    KWin - the KDE window manager
    This file is part of the KDE project.

    SPDX-FileCopyrightText: 2008 Cédric Borgese <cedric.borgese@gmail.com>
    SPDX-FileCopyrightText: 2008 Lucas Murray <lmurray@undefinedfire.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "wobblywindows_config.h"


// KConfigSkeleton
#include "geometrychangemodconfig.h"
#include "effects_interface.h"

#include <KLocalizedString>
#include <KPluginFactory>
#include <QLocale>
#include <kconfiggroup.h>

K_PLUGIN_CLASS(KWin::GeometryChangeModEffectConfig)

namespace KWin
{

//-----------------------------------------------------------------------------
// WARNING: This is (kinda) copied from wobblywindows.cpp

struct ParameterSet
{
    int stiffness;
    int drag;
    int move_factor;
};

static const ParameterSet set_0 = {
    15,
    80,
    10};

static const ParameterSet set_1 = {
    10,
    85,
    10};

static const ParameterSet set_2 = {
    6,
    90,
    10};

static const ParameterSet set_3 = {
    3,
    92,
    20};

static const ParameterSet set_4 = {
    1,
    97,
    25};

ParameterSet pset[5] = {set_0, set_1, set_2, set_3, set_4};

//-----------------------------------------------------------------------------

GeometryChangeModEffectConfig::GeometryChangeModEffectConfig(QObject *parent, const KPluginMetaData &data)
    : KCModule(parent, data)
{
    GeometryChangeModConfig::instance(QStringLiteral("kwinrc"));
    m_ui.setupUi(widget());
    if (QLocale::system().language() == QLocale::German) {
        translateToGerman();
    }

    addConfig(GeometryChangeModConfig::self(), widget());
    connect(m_ui.kcfg_WobblynessLevel, &QSlider::valueChanged, this, &GeometryChangeModEffectConfig::wobblinessChanged);
}

GeometryChangeModEffectConfig::~GeometryChangeModEffectConfig()
{
}

void GeometryChangeModEffectConfig::translateToGerman()
{
    m_ui.label_style->setText(QString::fromUtf8("Von Skripten verschobene Fenster:"));
    m_ui.kcfg_CrossFade->setText(QString::fromUtf8("Überblenden (nur beim Gleiten)"));
    m_ui.label_duration->setText(QString::fromUtf8("Dauer (von Skripten verschoben):"));
    m_ui.kcfg_Duration->setSuffix(QString::fromUtf8(" Millisekunden"));
    m_ui.label_excluded->setText(QString::fromUtf8("Ausgenommene Fensterklassen:"));
    m_ui.kcfg_CheckForUpdates->setText(QString::fromUtf8("Bei der Anmeldung nach Updates dieses Mods suchen (fragt GitHub einmal am Tag)"));
    m_ui.advancedGroup->setTitle(QString::fromUtf8("Erweitert"));
    m_ui.label_4->setText(QString::fromUtf8("&Steifigkeit:"));
    m_ui.label_5->setText(QString::fromUtf8("&Widerstand:"));
    m_ui.label_6->setText(QString::fromUtf8("&Bewegungsfaktor:"));
    m_ui.kcfg_MoveWobble->setText(QString::fromUtf8("Beim &Verschieben wabern"));
    m_ui.kcfg_ResizeWobble->setText(QString::fromUtf8("Beim &Größenändern wabern"));
    m_ui.kcfg_AdvancedMode->setText(QString::fromUtf8("Erweiterten &Modus aktivieren"));
    m_ui.basicGroup->setTitle(QString::fromUtf8("Wa&bbeln"));
    m_ui.label->setText(QString::fromUtf8("Weniger"));
    m_ui.label_2->setText(QString::fromUtf8("Mehr"));
    m_ui.kcfg_SnapStyle->setItemText(0, QString::fromUtf8("Wabern"));
    m_ui.kcfg_SnapStyle->setItemText(1, QString::fromUtf8("Gleiten"));
}

void GeometryChangeModEffectConfig::save()
{
    KCModule::save();

    OrgKdeKwinEffectsInterface interface(QStringLiteral("org.kde.KWin"),
                                         QStringLiteral("/Effects"),
                                         QDBusConnection::sessionBus());
    interface.reconfigureEffect(QStringLiteral("kwin4_effect_geometry_change_mod"));
}

void GeometryChangeModEffectConfig::wobblinessChanged()
{
    ParameterSet preset = pset[m_ui.kcfg_WobblynessLevel->value()];

    m_ui.kcfg_Stiffness->setValue(preset.stiffness);
    m_ui.kcfg_Drag->setValue(preset.drag);
    m_ui.kcfg_MoveFactor->setValue(preset.move_factor);
}

} // namespace

#include "wobblywindows_config.moc"

#include "moc_wobblywindows_config.cpp"
