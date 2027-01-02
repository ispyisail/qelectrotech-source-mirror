/*
	Copyright 2006-2026 The QElectroTech Team
	This file is part of QElectroTech.

	QElectroTech is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 2 of the License, or
	(at your option) any later version.

	QElectroTech is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with QElectroTech.  If not, see <http://www.gnu.org/licenses/>.
*/
#ifndef PLCADDRESSES_H
#define PLCADDRESSES_H

#include <QCoreApplication>
#include <QDialog>
#include <QMap>
#include <QPointer>
#include <QStringList>

#include "../properties/elementdata.h"

class Element;
class QComboBox;
class QLabel;
class QLineEdit;
class QUndoCommand;

/**
	The addresses of the points of a PLC card, counted on from the first
	one: I:2/0, I:2/1 ... The last number of the address is the point.
	With a number of points per word, the number before it goes up when
	the word is full: I0.7 is followed by I1.0. What stands between the
	two, and the zeros in front, stay as they were typed.
*/
class PlcAddresses
{
		Q_DECLARE_TR_FUNCTIONS(PlcAddresses)

	public:
			/// How an address counts
		struct Counting
		{
			int base = 10;      ///< 8, 10 or 16
			int word = 0;       ///< the points in a word, 0 for no words
		};

		static QStringList series(const QString &first, int count,
								  Counting counting,
								  QString *error = nullptr);
			/// Whether @p element is a PLC card with a list of points
		static bool isCard(const Element *element);
			/// The step giving the points of @p card of each type of
			/// @p first the addresses from that one on, those of other
			/// types staying as they are; nullptr if nothing changes
		static QUndoCommand *apply(
				Element *card,
				const QMap<ElementData::PlcIOType, QString> &first,
				Counting counting, QString *error = nullptr);
};

/**
	@brief The PlcAddressesDialog class
	Asks the first address of a PLC card, one for each type of point it
	has, and shows what the last one becomes. A field left empty leaves
	those points as they are.
*/
class PlcAddressesDialog : public QDialog
{
		Q_OBJECT

	public:
		explicit PlcAddressesDialog(Element *card, QWidget *parent = nullptr);

		void accept() override;
			/// Ask for @p card, and give it the addresses in one undo step
			/// @return false when Cancel was chosen
		static bool askFor(Element *card, QWidget *parent = nullptr);

	private:
		PlcAddresses::Counting counting() const;
		QMap<ElementData::PlcIOType, QString> first() const;
		void showLast();

		QPointer<Element> m_card;
		QMap<ElementData::PlcIOType, QLineEdit *> m_first;
		QMap<ElementData::PlcIOType, int> m_count;
		QComboBox *m_base = nullptr;
		QComboBox *m_word = nullptr;
		QLabel *m_last = nullptr;
};

#endif // PLCADDRESSES_H
