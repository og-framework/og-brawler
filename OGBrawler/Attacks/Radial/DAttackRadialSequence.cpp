// SPDX-License-Identifier: BUSL-1.1
// docs/DAttackRadialSequence-rationale.md · docs/DAttackRadialSequence-guards.md
#include "OGBrawler/Attacks/Radial/DAttackRadialSequence.h"
#include "OGSimulation/OGAssert.h"
#include "OGSimulation/DMathUtil.h"
#include <algorithm>
#include "glm/geometric.hpp"
#include "OGSimulation/SimTrig.h"
#include <glm/gtc/constants.hpp>

DAttackRadialSequence::DAttackRadialSequence(const std::vector<DAttackRadialSequencePoint>& attackPoints, float timeToReachZeroVelocity, glm::vec3 rotationAxis)
	: m_attackPoints(attackPoints)
	, m_accelerations()
	, m_velocityAtPoint()
	, m_timeToReachZeroVelocity(timeToReachZeroVelocity)
	, m_rotationAxis(rotationAxis)
	, m_fromRotationAxisToTurnAxis(dMathUtil::getRotationMatrix(m_rotationAxis, turnAxis()))
{
	OG_CHECK(attackPoints.size() >= 1, "attackPoints must have at least one point");
	OG_CHECK(attackPoints[0].time == 0.f, "First attack point must have time 0");

	auto getAccelerationAngleKnown = [](float t1, float t0, float w0, float o1, float o0) {
		const float dt = t1 - t0;
		return (2 * ((o1 - o0) - w0 * dt)) / (dt * dt);
	};

	auto getAngleAccelerationKnown = [](float t1, float t0, float w0, float a) {
		const float dt = t1 - t0;
		return w0*dt + a * 0.5f * (dt * dt);
	};

	auto getVelocity = [](float t1, float t0, float w0, float a) {
		return w0 + a * (t1 - t0);
	};

	auto getAccelerationVelocityKnown = [](float t1, float t0, float w1, float w0) {
		return (w1 - w0) / (t1 - t0);
	};

	m_velocityAtPoint.push_back(0.f);
	for (auto attackPointIt = m_attackPoints.begin(); attackPointIt != m_attackPoints.end(); ++attackPointIt)
	{
		auto attackPointNextIt = attackPointIt + 1;
		if (attackPointNextIt == m_attackPoints.end())
			break;

		const float t1 = attackPointNextIt->time;
		const float t0 = attackPointIt->time;
		OG_CHECK(t1 != t0, "Attack points must have different times");

		const float o1 = attackPointNextIt->angle;
		const float o0 = attackPointIt->angle;
		const float w0 = m_velocityAtPoint.back();
		const float a0 = getAccelerationAngleKnown(t1, t0, w0, o1, o0);
		const float w1 = getVelocity(t1, t0, w0, a0);
		m_accelerations.push_back(a0);
		m_velocityAtPoint.push_back(w1);
	}

	const float t1 = m_attackPoints.back().time + m_timeToReachZeroVelocity;
	const float t0 = m_attackPoints.back().time;
	const float w1 = 0.f;
	const float w0 = m_velocityAtPoint.back();
	const float a0 = getAccelerationVelocityKnown(t1, t0, w1, w0);
	m_accelerations.push_back(a0);
	const float w1Validation = getVelocity(t1, t0, w0, a0);
	m_velocityAtPoint.push_back(w1Validation);
	m_attackPoints.push_back({ t1, m_attackPoints.back().angle + getAngleAccelerationKnown(t1, t0, w0, a0), DAttackRadialSequenceState::WindDown});
}

float DAttackRadialSequence::getAngularAcceleration(float time) const
{
	for (auto attackPointIt = m_attackPoints.begin(); attackPointIt != m_attackPoints.end(); ++attackPointIt)
	{
		auto attackPointNextIt = attackPointIt + 1;
		if (time >= attackPointIt->time && time < attackPointNextIt->time)
			return m_accelerations[attackPointIt - m_attackPoints.begin()];

		if (attackPointNextIt == m_attackPoints.end())
			break;
	}

	return 0.f;
}

float DAttackRadialSequence::getAngle(float time) const
{
	if (time <= m_attackPoints.front().time)
		return m_attackPoints.front().angle;

	for (size_t i = 0; i + 1 < m_attackPoints.size(); ++i)
	{
		const float t0 = m_attackPoints[i].time;
		const float t1 = m_attackPoints[i + 1].time;
		if (time >= t0 && time < t1)
		{
			const float dt = time - t0;
			const float o0 = m_attackPoints[i].angle;
			const float w0 = m_velocityAtPoint[i];
			const float a  = m_accelerations[i];
			return o0 + w0 * dt + 0.5f * a * dt * dt;
		}
	}

	return m_attackPoints.back().angle;
}

float DAttackRadialSequence::getAngularVelocity(float time) const
{
	if (time <= m_attackPoints.front().time)
		return m_velocityAtPoint.front();

	for (size_t i = 0; i + 1 < m_attackPoints.size(); ++i)
	{
		const float t0 = m_attackPoints[i].time;
		const float t1 = m_attackPoints[i + 1].time;
		if (time >= t0 && time < t1)
		{
			const float dt = time - t0;
			const float w0 = m_velocityAtPoint[i];
			const float a  = m_accelerations[i];
			return w0 + a * dt;
		}
	}

	return m_velocityAtPoint.back();
}

float DAttackRadialSequence::getInitialAngle() const
{
	return m_attackPoints.front().angle;
}

float DAttackRadialSequence::getInitialVelocity() const
{
	return m_velocityAtPoint.front();
}

glm::vec2 DAttackRadialSequence::getDirection(unsigned int index) const
{
	const float angle = m_attackPoints[index].angle;
	return glm::vec2(simTrig::cos(angle), simTrig::sin(angle));
}

glm::vec3 DAttackRadialSequence::getRotationAxis() const
{
	return m_rotationAxis;
}

DAttackSegment DAttackRadialSequence::getAttackSegment(unsigned int index) const
{
	return DAttackSegment{ m_attackPoints[index].angle, m_attackPoints[index + 1].angle, index, getDAttackRadialSequenceState(index)};
}

DAttackSegment DAttackRadialSequence::getAttackSegment(float angle) const
{
	for (auto attackPointIt = m_attackPoints.begin(); attackPointIt != m_attackPoints.end(); ++attackPointIt)
	{
		auto attackPointNextIt = attackPointIt + 1;
		if (angle >= attackPointIt->angle && angle < attackPointNextIt->angle ||
			angle < attackPointIt->angle && angle >= attackPointNextIt->angle)
		{
			const unsigned int index = (attackPointIt - m_attackPoints.begin());
			return DAttackSegment{ attackPointIt->angle, attackPointNextIt->angle, index, getDAttackRadialSequenceState(index) };
		}
	}

	return DAttackSegment{ 0, 0, static_cast<unsigned int>(m_attackPoints.size()), DAttackRadialSequenceState ::Idle};
}

DAttackSegment DAttackRadialSequence::getAttackSegment(const glm::vec2& localDirection) const
{
	bool velocityIsPositive = m_velocityAtPoint[1] > 0.f;
	auto& firstPoint = m_attackPoints.front();
	glm::vec2 initialDirection(simTrig::cos(firstPoint.angle), simTrig::sin(firstPoint.angle));
	float initialAngle = firstPoint.angle;
	float angle = simTrig::orientedAngle(initialDirection, localDirection);

	if (velocityIsPositive)
	{ 
		if (angle < 0.f)
			angle += 2.f * glm::pi<float>();
	}
	else
	{
		if (angle <= 0.f)
			angle = std::abs(angle);
		else
			angle = 2.f * glm::pi<float>() - angle;
	}


	for (auto attackPointIt = m_attackPoints.begin(); attackPointIt != (m_attackPoints.end() - 1); ++attackPointIt)
	{
		auto attackPointNextIt = attackPointIt + 1;
		const float thisAngle = std::abs(attackPointIt->angle - initialAngle);
		const float nextAngle = std::abs(attackPointNextIt->angle - initialAngle);
		if (angle >= thisAngle && angle < nextAngle)
		{
			const unsigned int index = (attackPointIt - m_attackPoints.begin());
			return DAttackSegment{ attackPointIt->angle, attackPointNextIt->angle, index, getDAttackRadialSequenceState(index) };
		}
	}
	return DAttackSegment{ 0, 0, static_cast<unsigned int>(m_attackPoints.size()), DAttackRadialSequenceState::Idle };
}

DAttackRadialSequenceState DAttackRadialSequence::getDAttackRadialSequenceState(float angle) const
{
	for (auto attackPointIt = m_attackPoints.begin(); attackPointIt != m_attackPoints.end(); ++attackPointIt)
	{
		auto attackPointNextIt = attackPointIt + 1;
		if (angle >= attackPointIt->angle && angle < attackPointNextIt->angle ||
			angle < attackPointIt->angle && angle >= attackPointNextIt->angle)
		{
			const unsigned int index = (attackPointIt - m_attackPoints.begin());
			return getDAttackRadialSequenceState(index);
		}
	}

	return DAttackRadialSequenceState::Idle;
}

DAttackRadialSequenceState DAttackRadialSequence::getDAttackRadialSequenceState(unsigned int index) const
{
	return m_attackPoints[index].state;
}

float DAttackRadialSequence::getDuration() const
{
	// ⛔G-01  docs/DAttackRadialSequence-guards.md
	return m_attackPoints.back().time;
}

unsigned int DAttackRadialSequence::getAttackPointCount() const
{
	return static_cast<unsigned int>(m_attackPoints.size());
}

float DAttackRadialSequence::getAttackPointTime(unsigned int index) const
{
	return m_attackPoints[index].time;
}

unsigned int DAttackRadialSequence::getAttackSegmentCount() const
{
	return m_attackPoints.size() - 1;
}

glm::vec2 DAttackRadialSequence::getVectorInRotationPlane(glm::vec3 vectorInWorld) const
{
	if (glm::length(m_rotationAxis - turnAxis()) > 0.0001f)
		return simFrame::planar(glm::vec3(m_fromRotationAxisToTurnAxis * glm::vec4(vectorInWorld, 0.f)));
	else
		return simFrame::planar(vectorInWorld);
}

