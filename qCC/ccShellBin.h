#pragma once

// New shell: the bin.
// Delete moves an item out of the Scene list into a bin (it stays in memory) so it can be put back.
// The bin keeps the last few deletions; older ones, and everything on "Empty the bin" or on quitting,
// are deleted for good. Classic mode never uses it.

#include <QList>
#include <QObject>
#include <QString>

class ccGLWindowInterface;
class ccHObject;
class QMainWindow;

class ccShellBin : public QObject
{
	Q_OBJECT

  public:
	//! Adds the Edit menu commands and the status strip button (new shell only, once)
	static void Install(QMainWindow* window);

	//! Moves an item of the Scene list to the bin, in place of deleting it
	/** \return false if the bin is not in use (the caller then deletes the item as usual) **/
	static bool Take(ccHObject* object);

	//! Number of items in the bin
	int count() const
	{
		return static_cast<int>(m_items.size());
	}

  public Q_SLOTS:
	//! Puts the item deleted last back where it was
	void putBackLast();
	//! Deletes everything in the bin for good
	void empty();

  Q_SIGNALS:
	void changed();

  private:
	explicit ccShellBin(QObject* parent);
	~ccShellBin() override;

	struct Item
	{
		ccHObject* object      = nullptr;
		ccHObject* parent      = nullptr;
		int        parentId    = 0;
		int        childFlags  = 0;
		int        parentFlags = 0;
	};

	void putBack(int row);
	void destroy(const Item& item);

	QList<Item> m_items;
};
