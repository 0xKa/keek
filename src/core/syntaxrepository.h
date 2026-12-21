#pragma once

#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/Theme>

#include <QString>

KSyntaxHighlighting::Definition definitionForFile(const QString &fileName);
KSyntaxHighlighting::Definition definitionForLanguage(const QString &language);
KSyntaxHighlighting::Theme syntaxTheme(bool dark);
