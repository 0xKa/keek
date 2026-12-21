#include "syntaxrepository.h"

#include <KSyntaxHighlighting/Repository>

#include <QHash>

using namespace Qt::StringLiterals;

namespace
{
Q_GLOBAL_STATIC(KSyntaxHighlighting::Repository, repository)
}

KSyntaxHighlighting::Definition definitionForFile(const QString &fileName)
{
    return repository->definitionForFileName(fileName);
}

KSyntaxHighlighting::Definition definitionForLanguage(const QString &language)
{
    static const QHash<QString, QString> otherNames = {
        {u"shell"_s, u"bash"_s},
        {u"console"_s, u"bash"_s},
        {u"shell-session"_s, u"bash"_s},
        {u"golang"_s, u"go"_s},
        {u"docker"_s, u"dockerfile"_s},
    };
    const QString name = otherNames.value(language.toLower(), language.toLower());
    if (name.isEmpty()) {
        return {};
    }
    const KSyntaxHighlighting::Definition definition = repository->definitionForName(name);
    return definition.isValid() ? definition : repository->definitionForFileName(u"code."_s + name);
}

KSyntaxHighlighting::Theme syntaxTheme(bool dark)
{
    return repository->defaultTheme(dark ? KSyntaxHighlighting::Repository::DarkTheme : KSyntaxHighlighting::Repository::LightTheme);
}
