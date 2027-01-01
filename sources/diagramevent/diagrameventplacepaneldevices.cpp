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
#include "diagrameventplacepaneldevices.h"

#include "../diagram.h"
#include "../panel/panellayout.h"
#include "../panel/panelsnap.h"
#include "../qetgraphicsitem/element.h"
#include "../qetgraphicsitem/qetshapeitem.h"

#include <QCursor>
#include <QGraphicsRectItem>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsView>
#include <QPen>

DiagramEventPlacePanelDevices::DiagramEventPlacePanelDevices(
		Diagram *diagram, const QList<PanelBuilder::Candidate> &devices) :
	DiagramEventInterface(diagram)
{
	for (const auto &device : devices) {
		if (device.element && device.width_mm > 0 && device.height_mm > 0) {
			m_waiting << Waiting{device, device.element};
		}
	}
	if (m_waiting.isEmpty()) {
		return;
	}
	m_outline = new QGraphicsRectItem;
	m_outline->setZValue(1e6);
	m_outline->setAcceptedMouseButtons(Qt::NoButton);
	QPen pen(QColor(230, 0, 120), 2);
	pen.setCosmetic(true);
	m_outline->setPen(pen);
	m_outline->setBrush(QColor(230, 0, 120, 40));
	m_label = new QGraphicsSimpleTextItem(m_outline);
	m_label->setAcceptedMouseButtons(Qt::NoButton);
	m_label->setFlag(QGraphicsItem::ItemIgnoresTransformations);
	m_outline->hide();
	m_diagram->addItem(m_outline);
	m_running = true;
		//Where the pointer is now, when it is over the folio
	for (auto *view : m_diagram->views()) {
		if (view->underMouse()) {
			m_pointer = view->mapToScene(
						view->viewport()->mapFromGlobal(QCursor::pos()));
			m_outline->show();
		}
	}
	next();
	init();
}

DiagramEventPlacePanelDevices::~DiagramEventPlacePanelDevices()
{
	PanelSnap::end();
	delete m_outline;
	if (m_diagram) {
		for (auto *view : m_diagram->views()) {
			view->setContextMenuPolicy(Qt::DefaultContextMenu);
		}
	}
}

void DiagramEventPlacePanelDevices::init()
{
	for (auto *view : m_diagram->views()) {
		view->setContextMenuPolicy(Qt::NoContextMenu);
	}
}

QString DiagramEventPlacePanelDevices::current() const
{
	return m_waiting.isEmpty() ? QString() : m_waiting.first().device.label;
}

/**
	@brief DiagramEventPlacePanelDevices::mousePressEvent
	Left click: the device goes where its outline is, and the next one
	follows. A click beside the mounting surfaces does nothing.
	@param event
*/
void DiagramEventPlacePanelDevices::mousePressEvent(
		QGraphicsSceneMouseEvent *event)
{
	if (!m_running) {
		return;
	}
	if (event->button() == Qt::RightButton) {
		event->setAccepted(true);
		stop();
		return;
	}
	if (event->button() != Qt::LeftButton) {
		return;
	}
	event->setAccepted(true);
	if (m_diagram->isReadOnly()) {
		return;
	}
	if (!m_waiting.first().element) {
		m_waiting.removeFirst();
		next();
		return;
	}
	follow(event->scenePos());
	auto *surface = surfaceAt(m_pointer);
	if (!surface || !PanelBuilder::placeDevice(
				surface, m_waiting.first().device, m_outline->pos())) {
		return;
	}
	m_waiting.removeFirst();
	emit devicePlaced();
	next();
}

void DiagramEventPlacePanelDevices::mouseMoveEvent(
		QGraphicsSceneMouseEvent *event)
{
	if (!m_running) {
		return;
	}
	m_outline->show();
	follow(event->scenePos());
	event->setAccepted(true);
}

/**
	@brief DiagramEventPlacePanelDevices::next
	The first device waiting gets to the pointer, the tool ends without one
*/
void DiagramEventPlacePanelDevices::next()
{
		//Symbols deleted in the meantime
	while (!m_waiting.isEmpty() && !m_waiting.first().element) {
		m_waiting.removeFirst();
	}
	if (m_waiting.isEmpty()) {
		stop();
		return;
	}
	const auto &device = m_waiting.first().device;
	m_label->setText(m_waiting.size() > 1
			? tr("%1 (%n more)", "the device to place, and how many follow",
				 int(m_waiting.size()) - 1).arg(device.label)
			: device.label);
	PanelSnap::begin(m_diagram, QSizeF(device.width_mm, device.height_mm),
					 device.rail_axis_mm, device.element);
	follow(m_pointer);
}

/**
	@brief DiagramEventPlacePanelDevices::follow
	The outline with its middle at @a pointer, as large as the device is on
	the surface there
	@param pointer
*/
void DiagramEventPlacePanelDevices::follow(const QPointF &pointer)
{
	m_pointer = pointer;
	auto *surface = surfaceAt(pointer);
	if (!surface) {
		const auto surfaces = PanelLayout::surfaces(m_diagram);
		surface = surfaces.isEmpty() ? nullptr : surfaces.first();
	}
	const double k = surface ? PanelLayout(surface).mmPerUnit() : 1;
	const auto &device = m_waiting.first().device;
	const QSizeF size(device.width_mm / k, device.height_mm / k);
	const QPointF corner = pointer
			- QPointF(size.width() / 2, size.height() / 2);
	QPointF pos = Diagram::snapToGrid(corner);
	PanelSnap::snap(corner, &pos);
	m_outline->setRect(QRectF(QPointF(), size));
	m_outline->setPos(pos);
	m_label->setPos(size.width(), size.height());
}

QetShapeItem *DiagramEventPlacePanelDevices::surfaceAt(
		const QPointF &pos) const
{
	for (auto *surface : PanelLayout::surfaces(m_diagram)) {
		if (PanelLayout(surface).sceneRect().contains(pos)) {
			return surface;
		}
	}
	return nullptr;
}

void DiagramEventPlacePanelDevices::stop()
{
	m_running = false;
	if (m_outline) {
		m_outline->hide();
	}
	PanelSnap::end();
	emit finish();
}
