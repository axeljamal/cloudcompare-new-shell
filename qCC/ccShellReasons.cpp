#include "ccShellReasons.h"

#include <QAction>
#include <QCoreApplication>
#include <QHash>

namespace
{
	struct Row
	{
		const char* name;
		const char* words;
	};

	const Row c_rows[] = {
#include "ccShellReasons.inc"
	};
} // namespace

QString ccShellReasons::Why(const QAction* action)
{
	if (!action || action->isEnabled())
	{
		return {};
	}

	static const QHash<QString, const char*> s_words = []()
	{
		QHash<QString, const char*> words;
		for (const Row& row : c_rows)
		{
			words.insert(QString::fromLatin1(row.name), row.words);
		}
		return words;
	}();

	const char* words = s_words.value(action->objectName(), nullptr);
	return words ? QCoreApplication::translate("ccShellReasons", words) : QString();
}
