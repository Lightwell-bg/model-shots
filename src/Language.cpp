#include "Language.h"

#include <QCoreApplication>
#include <QDebug>
#include <QPointer>
#include <QSettings>
#include <QTranslator>

namespace ms {
namespace {

Language g_language = Language::Russian;
QPointer<QTranslator> g_translator;  // the installed one, owned by the application object
QString g_pathOverride[2];           // tests only, indexed by Language

// Russian needs no application translator, only Qt's own texts (standard buttons, context
// menus); English is the other way round.
QString translationPath(Language language) {
    const QString& replaced = g_pathOverride[int(language)];
    if (!replaced.isEmpty()) return replaced;
    return language == Language::English ? QStringLiteral(":/i18n/modelshots_en.qm")
                                         : QStringLiteral(":/i18n/qtbase_ru.qm");
}

}  // namespace

QString languageCode(Language language) {
    return language == Language::English ? QStringLiteral("en") : QStringLiteral("ru");
}

bool parseLanguageCode(const QString& code, Language* out) {
    for (Language l : {Language::Russian, Language::English}) {
        if (code == languageCode(l)) {
            if (out) *out = l;
            return true;
        }
    }
    return false;
}

Language initialLanguage(QSettings* settings, const QStringList& uiLanguages) {
    if (settings) {
        const QString key = QString::fromLatin1(kLanguageKey);
        Language saved = Language::Russian;
        if (parseLanguageCode(settings->value(key).toString(), &saved)) return saved;
        QStringList keys = settings->allKeys();
        keys.removeAll(key);  // an unusable saved value counts as "nothing saved"
        if (!keys.isEmpty()) return Language::Russian;
    }
    const QString first = uiLanguages.value(0).section(u'-', 0, 0).section(u'_', 0, 0);
    return first.compare(QStringLiteral("ru"), Qt::CaseInsensitive) == 0 ? Language::Russian
                                                                          : Language::English;
}

bool setLanguage(Language language) {
    if (g_translator && g_language == language) return true;
    const QString file = translationPath(language);
    auto* translator = new QTranslator(QCoreApplication::instance());
    if (!translator->load(file) || translator->isEmpty()) {
        qWarning() << "Translation resource is missing or damaged:" << file;
        delete translator;
        return false;
    }
    g_language = language;
    if (g_translator) {
        QCoreApplication::removeTranslator(g_translator);
        delete g_translator;
    }
    g_translator = translator;
    QCoreApplication::installTranslator(translator);
    return true;
}

Language currentLanguage() { return g_language; }

void setTranslationPath(Language language, const QString& path) { g_pathOverride[int(language)] = path; }

}  // namespace ms
