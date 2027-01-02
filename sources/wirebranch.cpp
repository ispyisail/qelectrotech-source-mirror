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
#include "wirebranch.h"

#include "diagram.h"
#include "qetgraphicsitem/conductor.h"
#include "qetgraphicsitem/element.h"
#include "qetgraphicsitem/terminal.h"

#include <QLineF>

#include <algorithm>
#include <cmath>

namespace {
		/// How far from a wire it still is let go on it
	constexpr qreal reach = 5;

	/**
		@return the point of the stretch @a a - @a b nearest to @a pos; the
		one straight before the terminal at @a dock if that is as near, so
		that the branch has no small step in it
	*/
	QPointF pointOn(const QPointF &a, const QPointF &b, const QPointF &pos,
					const QPointF &dock)
	{
		const auto foot = [&a, &b](const QPointF &p) {
			const QPointF d = b - a;
			const qreal length = QPointF::dotProduct(d, d);
			if (qFuzzyIsNull(length))
				return a;
			return a + d * qBound(
						0., QPointF::dotProduct(p - a, d) / length, 1.);
		};
		const QPointF straight = foot(dock);
		return QLineF(straight, pos).length() <= reach ? straight : foot(pos);
	}

	/**
		@return the way from @a from to @a target behind it: out of the
		terminal, past the side of the symbol, and back; straight it would
		run through the symbol and over its other pins. Empty when the
		target is not behind. Another wire which runs the way the terminal
		looks (@a along) is met from the side, not run along. One across,
		with the stretch @a a - @a b, which does not reach past the side of
		the symbol is met at the target, not from outside over its end.
	*/
	QList<QPointF> wayRound(const Terminal *from, const QPointF &target,
							bool along, const QPointF &a, const QPointF &b)
	{
		constexpr qreal step = 10;
		const Qet::Orientation orientation = from->orientation();
		const bool upright =
				orientation == Qet::North || orientation == Qet::South;
		const qreal out =
				orientation == Qet::North || orientation == Qet::West ? -1 : 1;
			//As if the terminal looked up or down; turned back at the end
		const auto turned = [upright](const QPointF &p) {
			return upright ? p : p.transposed();
		};
		const QPointF dock = turned(from->dockConductor());
		const QPointF end = turned(target);
		const qreal ahead = (end.y() - dock.y()) * out;
			//Straight beside the terminal, over another pin on that side of
			//the symbol: one step out first
		if (qAbs(ahead) < 0.01 && from->parentElement()) {
			const QPointF out_of_it {0, out * step};
			for (const Terminal *pin : from->parentElement()->terminals()) {
				const QPointF other = pin->dockConductor();
				if (pin != from && QLineF(other, pointOn(from->dockConductor(),
						target, other, other)).length() < 1)
					return {from->dockConductor(), turned(dock + out_of_it),
							turned(end + out_of_it), target};
			}
		}
		if (ahead >= 0)
			return {};
		QRectF body(from->dockConductor(), QSizeF());
		if (const Element *element = from->parentElement())
			body = element->mapRectToScene(element->boundingRect());
		const qreal left = turned(body.topLeft()).x();
		const qreal right = turned(body.bottomRight()).x();
		const bool to_right = end.x() > dock.x();
			//Whole steps from the pin, so that it stays on the grid
		const qreal steps = std::floor((to_right ? right - dock.x()
												 : dock.x() - left) / step) + 1;
		qreal side = dock.x() + (to_right ? 1 : -1) * qMax(1., steps) * step;
		if (along) {
				//A wire close to the symbol: between the two
			const qreal edge = to_right ? right : left;
			if (to_right ? end.x() > edge && end.x() <= side
						 : end.x() < edge && end.x() >= side)
				side = (edge + end.x()) / 2;
		} else if (to_right ? end.x() > side : end.x() < side) {
			side = end.x();
		}
		const qreal before = dock.y() + out * step;
		QList<QPointF> way {dock, {dock.x(), before}, {side, before}};
		const QPointF corner = turned({side, end.y()});
		const qreal edge = out < 0 ? turned(body.bottomRight()).y()
								   : turned(body.topLeft()).y();
		const qreal room = (edge - end.y()) * out;
		if (!along && side != end.x() && room > 0
				&& QLineF(corner, pointOn(a, b, corner, corner)).length() > 0.01) {
			const qreal near = end.y() + out * qMin(step, room / 2);
			way << QPointF(side, near) << QPointF(end.x(), near);
		} else {
			way << QPointF(side, end.y());
		}
		if (way.last() != end)
			way << end;
		for (QPointF &point : way)
			point = turned(point);
		return way;
	}

		/// The way from @a from to @a target on the stretch @a a - @a b of a
		/// wire
	QList<QPointF> wayTo(const Terminal *from, const QPointF &target,
						 const QPointF &a, const QPointF &b)
	{
		const QPointF dock = from->dockConductor();
		const Qet::Orientation orientation = from->orientation();
		const bool upright =
				orientation == Qet::North || orientation == Qet::South;
		const bool stretch_is_upright =
				qAbs(a.x() - b.x()) < qAbs(a.y() - b.y());
		const QList<QPointF> round =
				wayRound(from, target, upright == stretch_is_upright, a, b);
		if (!round.isEmpty())
			return round;
		if (qFuzzyIsNull(dock.x() - target.x())
				|| qFuzzyIsNull(dock.y() - target.y()))
			return {dock, target};
			//It meets the other wire at a right angle
		if (upright == stretch_is_upright)
			return {dock,
					upright ? QPointF(dock.x(), target.y())
								   : QPointF(target.x(), dock.y()),
					target};
		const QPointF middle = (dock + target) / 2;
		if (upright)
			return {dock, {dock.x(), middle.y()},
					{target.x(), middle.y()}, target};
		return {dock, {middle.x(), dock.y()},
				{middle.x(), target.y()}, target};
	}

	qreal lengthOf(const QList<QPointF> &points)
	{
		qreal length = 0;
		for (int i = 1; i < points.size(); ++i)
			length += QLineF(points.at(i - 1), points.at(i)).length();
		return length;
	}
}

WireBranch wireBranchAt(Terminal *from, const QPointF &pos)
{
	Diagram *diagram = from ? from->diagram() : nullptr;
	if (!diagram)
		return {};

	const QPointF dock = from->dockConductor();
	Conductor *wire = nullptr;
	QList<QPointF> points;
	QPointF target;
	int stretch = 0;
	qreal nearest = reach;
	const QList<Conductor *> wires = diagram->conductors();
	for (Conductor *candidate : wires) {
		const QList<QPointF> way = candidate->scenePoints();
		for (int i = 1; i < way.size(); ++i) {
			const QPointF point = pointOn(way.at(i - 1), way.at(i), pos, dock);
			const qreal distance = QLineF(point, pos).length();
			if (distance > nearest || (wire && distance == nearest))
				continue;
			nearest = distance;
			wire = candidate;
			points = way;
			target = point;
			stretch = i;
		}
	}
	if (!wire)
		return {};

	const QPointF a = points.at(stretch - 1), b = points.at(stretch);
	QList<QPointF> start = wayTo(from, target, a, b);

		//One which went round the symbol may meet the wire before the point
		//it was let go on: it ends there, and does not run along to it
	if (start.size() > 2) {
		const QPointF met = start.at(start.size() - 2);
		if (QLineF(met, pointOn(a, b, met, met)).length() < 0.01) {
			start.removeLast();
			target = met;
		}
	}

		//The two ways on, from the branch to each end of the wire
	QList<QPointF> to_start = points.mid(0, stretch);
	std::reverse(to_start.begin(), to_start.end());
	QList<WireBranch> ways {{wire->terminal1, to_start, nullptr},
							{wire->terminal2, points.mid(stretch), nullptr}};
	if (lengthOf(QList<QPointF>{target} + ways.at(1).points)
			< lengthOf(QList<QPointF>{target} + ways.at(0).points))
		ways.swapItemsAt(0, 1);

	for (const WireBranch &way : std::as_const(ways)) {
		if (!from->canBeLinkedTo(way.terminal))
			continue;
		WireBranch branch {way.terminal, start, nullptr};
		for (const QPointF &point : way.points)
			if (point != branch.points.last())
				branch.points << point;
		return branch;
	}
	WireBranch none;
	none.refused = ways.first().terminal;
	return none;
}
