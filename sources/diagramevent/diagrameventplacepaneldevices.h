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
#ifndef DIAGRAMEVENTPLACEPANELDEVICES_H
#define DIAGRAMEVENTPLACEPANELDEVICES_H

#include "../panel/panelbuilder.h"
#include "diagrameventinterface.h"

#include <QList>
#include <QPointF>
#include <QPointer>

class Element;
class QGraphicsRectItem;
class QGraphicsSimpleTextItem;
class QetShapeItem;

/**
	@brief The DiagramEventPlacePanelDevices class
	The devices of the schematic onto a cabinet layout by hand: each one
	follows the pointer in turn, as an outline of its size with its label.
	A left click on a mounting surface places it, one undo step for each,
	and the next one follows until all are placed. One taken back by an
	undo follows again, one placed in another way meanwhile does not.
	Escape or a right click stops. With the setting for it (PanelSnap) a device stops at its
	neighbours and on the DIN rails.
*/
class DiagramEventPlacePanelDevices : public DiagramEventInterface
{
	Q_OBJECT

	public:
			/// devices without a size are left out; isRunning() is false
			/// when none is left
		DiagramEventPlacePanelDevices(
				Diagram *diagram, const QList<PanelBuilder::Candidate> &devices);
		~DiagramEventPlacePanelDevices() override;

		void mousePressEvent (QGraphicsSceneMouseEvent *event) override;
		void mouseMoveEvent  (QGraphicsSceneMouseEvent *event) override;
		void init() override;

		void mouseReleaseEvent (QGraphicsSceneMouseEvent *event) override;

			/// the label of the device at the pointer
		QString current() const;

	signals:
		void devicePlaced();

	private:
		void next();
		void startSnap();
		void follow(const QPointF &pointer);
		QetShapeItem *surfaceAt(const QPointF &pos) const;
		void stop();

		struct Device {
			PanelBuilder::Candidate device;
				/// the symbol can go while the others are placed
			QPointer<Element> element;
				/// what the click put on the layout, off it after an undo
			QPointer<Element> picture;
		};
		QList<Device> m_devices;
			/// the device at the pointer, -1 when none is left
		int m_current{-1};
		bool m_placing{false};
		QGraphicsRectItem *m_outline{nullptr};
		QGraphicsSimpleTextItem *m_label{nullptr};
		QPointF m_pointer;
};

#endif // DIAGRAMEVENTPLACEPANELDEVICES_H
