#pragma once

// Interface language. Russian is the source language of every tr() text; English comes from
// translations/modelshots_en.ts, compiled into the program resources.

#include <QString>
#include <QStringList>

class QSettings;

namespace ms {

enum class Language { Russian, English };

inline constexpr char kLanguageKey[] = "ui/language";

QString languageCode(Language language);  // "ru" / "en"
bool parseLanguageCode(const QString& code, Language* out);

// Language to start with: a valid saved "ui/language" wins; settings that already hold anything
// else belong to a user of the Russian-only versions; a new user gets Russian when the first
// system UI language is Russian, otherwise English. `settings` may be null.
Language initialLanguage(QSettings* settings, const QStringList& uiLanguages);

// Installs the translator of `language` (and removes the previous one); widgets then receive
// QEvent::LanguageChange. Repeated calls with the same language do nothing. The new catalog is
// loaded first: if it cannot be read, false is returned and the previous translator and language
// stay. GUI thread only, and not while a render job runs (its worker threads translate).
bool setLanguage(Language language);
Language currentLanguage();

// Test hook: load the catalog of `language` from `path`; an empty path restores the built-in one.
void setTranslationPath(Language language, const QString& path);

}  // namespace ms
