#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerCameraDirector-rationale.md · docs/BrawlerCameraDirector-guards.md

#include "OGBrawler/BrawlerControlsHud.h"
#include "OGBrawler/DAttackCamera.h"
#include "OGBrawler/Presentation/OrbitCameraView.h"

#include "glm/gtc/quaternion.hpp"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <vector>

namespace brawlerCameraDirector
{
using brawlerControlsHud::CameraView;

inline constexpr float kViewBlendSeconds = 0.25f;

inline std::optional<CameraView> viewFor(std::size_t localBrawlers)
{
	if (localBrawlers == 0u)
		return std::nullopt;
	if (localBrawlers == 1u)
		return CameraView::Solo;
	return CameraView::Shared;
}

inline bool reseedsSoloCamera(bool desiredIsOwnBrawler, bool viewingShared, bool blendToDesiredPending)
{
	// ⛔G-02  docs/BrawlerCameraDirector-guards.md
	return desiredIsOwnBrawler
		&& viewingShared
		&& !blendToDesiredPending;
}

struct SoloLookControls
{
	bool blockLook = false;
	glm::vec2 lookUnits{ 0.f };
	glm::vec2 aimStick{ 0.f };
};

struct SoloGround
{
	glm::vec3 upUe{ dAttackCameraBehaviour::kCameraUp };
	bool supported = false;
};

struct SoloSeed
{
	dAttackCameraBehaviour::OrbitCameraState state;
	float targetPitchDeg;
};

inline SoloSeed soloSeed(float isoPitchUeDeg, float isoYawUeDeg, const dAttackCameraBehaviour::OrbitCameraSettings& settings)
{
	const dAttackCameraBehaviour::OrbitCameraState state = dAttackCameraBehaviour::seedFromUERotation(isoPitchUeDeg, isoYawUeDeg, settings);
	const float targetPitchDeg = dAttackCameraBehaviour::pitchDegFromUEPitchDegrees(isoPitchUeDeg, settings);
	return SoloSeed{ state, targetPitchDeg };
}

inline dAttackCameraBehaviour::OrbitCameraInput soloCameraInput(const SoloLookControls& controls,
	const std::optional<SoloGround>& ground, float isoPitchUeDeg, float isoYawUeDeg, bool invertMouseX,
	const dAttackCameraBehaviour::OrbitCameraSettings& settings)
{
	const float targetPitchDeg = dAttackCameraBehaviour::pitchDegFromUEPitchDegrees(isoPitchUeDeg, settings);
	const float mouseXSign = invertMouseX ? -1.f : 1.f;
	const glm::vec3 groundUp = ground.has_value()
		? ground->upUe
		: dAttackCameraBehaviour::kCameraUp;
	const bool groundSupported = ground.has_value() && ground->supported;
	const glm::vec3 targetUp = dAttackCameraBehaviour::cameraTargetUp(groundUp, groundSupported);
	// ⛔G-01  docs/BrawlerCameraDirector-guards.md
	return dAttackCameraBehaviour::OrbitCameraInput{ controls.blockLook,
		glm::vec2(mouseXSign * controls.lookUnits.x, controls.lookUnits.y), glm::vec2(controls.aimStick.x, -controls.aimStick.y), targetPitchDeg, targetUp,
		groundUp, groundSupported, dAttackCameraBehaviour::yawDegFromUEYawDegrees(isoYawUeDeg) };
}

struct SoloBoom
{
	dAttackCameraBehaviour::WorldView view;
	float armLength;
	float renderedFovDeg;
};

inline SoloBoom soloBoom(const dAttackCameraBehaviour::OrbitCameraState& state, float targetPitchDeg,
	const dAttackCameraBehaviour::OrbitCameraSettings& settings, float aspect)
{
	const dAttackCameraBehaviour::WorldView view = dAttackCameraBehaviour::worldView(state, settings);
	const float armLength = dAttackCameraBehaviour::boomLength(state.pitchDeg, targetPitchDeg, settings);
	const float renderedFovDeg = dAttackCameraBehaviour::horizontalFovDeg(
		dAttackCameraBehaviour::fovAtPitch(state.pitchDeg, targetPitchDeg, settings), settings.fovAxis, aspect);
	return SoloBoom{ view, armLength, renderedFovDeg };
}

struct SharedLens
{
	dAttackCameraBehaviour::IsoFramingSettings framing;
	float renderedFovDegrees;
};

inline SharedLens sharedLens(bool matchSolo, const dAttackCameraBehaviour::IsoFramingSettings& own,
	const dAttackCameraBehaviour::OrbitCameraSettings& solo, float aspect)
{
	const dAttackCameraBehaviour::IsoFramingSettings framing = dAttackCameraBehaviour::resolveIsoFraming(
		matchSolo, own, solo, aspect);
	const float renderedFovDegrees = dAttackCameraBehaviour::horizontalFovDeg(framing.fovDeg, framing.fovAxis, aspect);
	return SharedLens{ framing, renderedFovDegrees };
}

struct SharedFollow
{
	float deadzone;
	float stopCm;
	float posLerp;
};

template <typename Math>
struct GroupFraming
{
	float halfScreenH;
	float halfScreenV;
	float targetDistance;
	typename Math::Vector targetLocation;
	dAttackCameraBehaviour::FollowStep step;
};

template <typename Math>
GroupFraming<Math> frameGroup(const typename Math::Points& positions, const typename Math::Quat& cameraQuat,
	const typename Math::Vector& cameraForward, const typename Math::Vector& currentLocation, bool tracking,
	float deltaSeconds, const dAttackCameraBehaviour::IsoFramingSettings& framing, float aspect, const SharedFollow& follow)
{
	using Vector = typename Math::Vector;
	using Quat = typename Math::Quat;
	using Box = typename Math::Box;

	Box box(positions);

	const Quat invCameraRot = cameraQuat.Inverse();
	Vector corners[8];
	box.GetVertices(corners);
	Box cameraLocalBox(Math::ForceInitToZero);
	for (const Vector& corner : corners)
	{
		cameraLocalBox += invCameraRot.RotateVector(corner);
	}
	const Vector cameraLocalExtent = cameraLocalBox.GetExtent();
	const float halfScreenH = cameraLocalExtent.Y;
	const float halfScreenV = cameraLocalExtent.Z;

	const float targetDistance = dAttackCameraBehaviour::isoFramingDistance(halfScreenH, halfScreenV, aspect, framing);

	const Vector targetCenter   = box.GetCenter();
	const Vector targetLocation = targetCenter - cameraForward * targetDistance;

	const dAttackCameraBehaviour::FollowStep step = dAttackCameraBehaviour::followStep(
		glm::dvec3(currentLocation.X, currentLocation.Y, currentLocation.Z),
		glm::dvec3(targetLocation.X, targetLocation.Y, targetLocation.Z),
		tracking, deltaSeconds, follow.posLerp, follow.deadzone, follow.stopCm);
	return GroupFraming<Math>{ halfScreenH, halfScreenV, targetDistance, targetLocation, step };
}

inline constexpr float kIsoPitchDeg = -60.f;
inline constexpr float kIsoYawDeg = 0.f;
inline constexpr float kIsoFovDeg = 11.33f;
inline constexpr float kIsoMinDistanceCm = 2000.f;
inline constexpr float kIsoMaxDistanceCm = 25000.f;
inline constexpr float kIsoMarginHCm = 400.f;
inline constexpr float kIsoMarginVCm = 300.f;
inline constexpr float kIsoPositionDeadzoneCm = 100.f;
inline constexpr float kIsoPositionStopCm = 10.f;
inline constexpr float kIsoPositionLerpSpeed = 6.f;
inline constexpr bool kIsoMatchSolo = true;
inline constexpr bool kInvertMouseX = false;
inline constexpr float kRotationEqualsToleranceDeg = 0.01f;
inline constexpr float kNearlyEqualTolerance = 1.e-8f;
inline constexpr float kReferenceAspect = 16.f / 9.f;

struct IsoSettings
{
	float pitchDeg = kIsoPitchDeg;
	float yawDeg = kIsoYawDeg;
	dAttackCameraBehaviour::IsoFramingSettings framing{ kIsoFovDeg, dAttackCameraBehaviour::kFovAxis, kIsoMarginHCm,
		kIsoMarginVCm, kIsoMinDistanceCm, kIsoMaxDistanceCm };
	bool matchSolo = kIsoMatchSolo;
	SharedFollow follow{ kIsoPositionDeadzoneCm, kIsoPositionStopCm, kIsoPositionLerpSpeed };
};

struct Settings
{
	dAttackCameraBehaviour::OrbitCameraSettings orbit;
	bool invertMouseX = kInvertMouseX;
	IsoSettings iso;
	float viewBlendSeconds = kViewBlendSeconds;
};

struct GlmCameraMath
{
	struct Vector
	{
		double X = 0.0;
		double Y = 0.0;
		double Z = 0.0;

		Vector() = default;
		Vector(double x, double y, double z) : X(x), Y(y), Z(z) {}

		Vector operator+(const Vector& v) const { return Vector(X + v.X, Y + v.Y, Z + v.Z); }
		Vector operator-(const Vector& v) const { return Vector(X - v.X, Y - v.Y, Z - v.Z); }
		Vector operator*(double scale) const { return Vector(X * scale, Y * scale, Z * scale); }
		friend Vector operator*(double scale, const Vector& v) { return v * scale; }
	};

	static Vector crossProduct(const Vector& a, const Vector& b)
	{
		return Vector(a.Y * b.Z - a.Z * b.Y, a.Z * b.X - a.X * b.Z, a.X * b.Y - a.Y * b.X);
	}

	struct Quat
	{
		double X = 0.0;
		double Y = 0.0;
		double Z = 0.0;
		double W = 1.0;

		Quat Inverse() const { return Quat{ -X, -Y, -Z, W }; }

		Vector RotateVector(const Vector& v) const
		{
			const Vector q(X, Y, Z);
			const Vector tt = 2.f * crossProduct(q, v);
			const Vector result = v + (W * tt) + crossProduct(q, tt);
			return result;
		}

		Vector GetForwardVector() const { return RotateVector(Vector(1.f, 0.f, 0.f)); }
	};

	enum class ForceInit
	{
		Zero
	};
	static constexpr ForceInit ForceInitToZero = ForceInit::Zero;

	using Points = std::vector<Vector>;

	struct Box
	{
		Vector Min;
		Vector Max;
		bool IsValid = false;

		explicit Box(ForceInit) {}

		explicit Box(const Points& points)
		{
			for (const Vector& point : points)
			{
				*this += point;
			}
		}

		Box& operator+=(const Vector& other)
		{
			if (IsValid)
			{
				Min.X = Min.X <= other.X ? Min.X : other.X;
				Min.Y = Min.Y <= other.Y ? Min.Y : other.Y;
				Min.Z = Min.Z <= other.Z ? Min.Z : other.Z;
				Max.X = Max.X >= other.X ? Max.X : other.X;
				Max.Y = Max.Y >= other.Y ? Max.Y : other.Y;
				Max.Z = Max.Z >= other.Z ? Max.Z : other.Z;
			}
			else
			{
				Min = Max = other;
				IsValid = true;
			}
			return *this;
		}

		void GetVertices(Vector (&vertices)[8]) const
		{
			vertices[0] = Vector(Min);
			vertices[1] = Vector(Min.X, Min.Y, Max.Z);
			vertices[2] = Vector(Min.X, Max.Y, Min.Z);
			vertices[3] = Vector(Max.X, Min.Y, Min.Z);
			vertices[4] = Vector(Max.X, Max.Y, Min.Z);
			vertices[5] = Vector(Max.X, Min.Y, Max.Z);
			vertices[6] = Vector(Min.X, Max.Y, Max.Z);
			vertices[7] = Vector(Max);
		}

		Vector GetCenter() const { return Vector((Min + Max) * 0.5f); }
		Vector GetExtent() const { return 0.5f * (Max - Min); }
	};

	static Quat quatOfRotator(double pitchDeg, double yawDeg, double rollDeg)
	{
		const double degToRad = 3.141592653589793238462643383279502884197169399 / (180.0);
		const double radsDividedBy2 = degToRad / 2.0;
		const double pitchNoWinding = std::fmod(pitchDeg, 360.0);
		const double yawNoWinding = std::fmod(yawDeg, 360.0);
		const double rollNoWinding = std::fmod(rollDeg, 360.0);
		const double sp = std::sin(pitchNoWinding * radsDividedBy2);
		const double cp = std::cos(pitchNoWinding * radsDividedBy2);
		const double sy = std::sin(yawNoWinding * radsDividedBy2);
		const double cy = std::cos(yawNoWinding * radsDividedBy2);
		const double sr = std::sin(rollNoWinding * radsDividedBy2);
		const double cr = std::cos(rollNoWinding * radsDividedBy2);
		Quat rotation;
		rotation.X = cr * sp * sy - sr * cp * cy;
		rotation.Y = -cr * sp * cy - sr * cp * sy;
		rotation.Z = cr * cp * sy - sr * sp * cy;
		rotation.W = cr * cp * cy + sr * sp * sy;
		return rotation;
	}

	static Vector forwardOf(const Quat& quat) { return quat.GetForwardVector(); }
	static void add(Points& points, const Vector& point) { points.push_back(point); }
};

inline bool isNearlyEqual(float a, float b)
{
	return std::fabs(a - b) <= kNearlyEqualTolerance;
}

inline double normalizedAxisDeg(double angleDeg)
{
	double angle = std::fmod(angleDeg, 360.0);
	if (angle < 0.0)
		angle += 360.0;
	if (angle > 180.0)
		angle -= 360.0;
	return angle;
}

struct ViewRotator
{
	double pitchDeg = 0.0;
	double yawDeg = 0.0;
	double rollDeg = 0.0;
};

inline bool rotatorEquals(const ViewRotator& a, const ViewRotator& b, double toleranceDeg)
{
	return std::fabs(normalizedAxisDeg(a.pitchDeg - b.pitchDeg)) <= toleranceDeg
		&& std::fabs(normalizedAxisDeg(a.yawDeg - b.yawDeg)) <= toleranceDeg
		&& std::fabs(normalizedAxisDeg(a.rollDeg - b.rollDeg)) <= toleranceDeg;
}

struct ViewPoint
{
	glm::dvec3 locationUe{ 0.0 };
	ViewRotator rotation;
	float horizontalFovDeg = 0.f;
};

inline ViewPoint blendViewPoints(const ViewPoint& from, const ViewPoint& to, float weight)
{
	ViewPoint out;
	out.locationUe = from.locationUe + static_cast<double>(weight) * (to.locationUe - from.locationUe);
	const ViewRotator delta{ normalizedAxisDeg(to.rotation.pitchDeg - from.rotation.pitchDeg),
		normalizedAxisDeg(to.rotation.yawDeg - from.rotation.yawDeg), normalizedAxisDeg(to.rotation.rollDeg - from.rotation.rollDeg) };
	out.rotation = ViewRotator{ from.rotation.pitchDeg + weight * delta.pitchDeg, from.rotation.yawDeg + weight * delta.yawDeg,
		from.rotation.rollDeg + weight * delta.rollDeg };
	out.horizontalFovDeg = from.horizontalFovDeg + weight * (to.horizontalFovDeg - from.horizontalFovDeg);
	return out;
}

inline glm::dvec3 ueCentimetresOfSim(const glm::vec3& simMetres)
{
	return glm::dvec3(orbitCameraView::ueDirectionOfSim(simMetres)) * orbitCameraView::kUeCentimetresPerMetre;
}

inline glm::dvec3 simMetresOfUe(const glm::dvec3& ueCentimetres)
{
	return orbitCameraView::simDirectionOfUe(ueCentimetres) / orbitCameraView::kUeCentimetresPerMetre;
}

struct LocalBrawler
{
	std::uint64_t key = 0u;
	glm::vec3 position{ 0.f };
	glm::vec3 boomPivot{ 0.f };
	SoloLookControls controls;
	std::optional<SoloGround> ground;
};

struct FrameInput
{
	float deltaSeconds = 0.f;
	float aspect = kReferenceAspect;
	std::vector<LocalBrawler> brawlers;
};

struct View
{
	CameraView mode = CameraView::Solo;
	glm::vec3 eye{ 0.f };
	glm::quat rotation{ 1.f, 0.f, 0.f, 0.f };
	float horizontalFovDeg = 0.f;
	float verticalFovDeg = 0.f;
	float boomLengthMetres = 0.f;
	bool blending = false;
	bool reseeded = false;
};

template <typename Math>
class Director
{
public:
	explicit Director(const Settings& settings = Settings{}) : m_settings(settings) {}

	const Settings& settings() const { return m_settings; }

	std::optional<View> step(const FrameInput& frame)
	{
		bool reseeded = false;
		const std::optional<CameraView> view = viewFor(frame.brawlers.size());
		if (view.has_value())
		{
			const Target desired = *view == CameraView::Solo ? Target{ CameraView::Solo, frame.brawlers.front().key }
															  : Target{ CameraView::Shared, 0u };
			if (*view == CameraView::Shared && !m_shared.has_value())
			{
				m_shared = spawnShared();
			}
			const std::optional<Target> viewing = m_pending.has_value() ? m_pending : m_committed;
			const bool viewingShared = viewing.has_value() && viewing->view == CameraView::Shared;
			const bool blendToDesiredPending = m_pending.has_value() && *m_pending == desired;
			const auto rig = m_rigs.find(desired.key);
			if (desired.view == CameraView::Solo && rig != m_rigs.end()
				&& reseedsSoloCamera(true, viewingShared, blendToDesiredPending))
			{
				seed(rig->second, frame.aspect);
				reseeded = true;
			}
			setViewTarget(desired);
		}
		integrateRigs(frame);
		tickShared(frame);
		if (!view.has_value() || !m_committed.has_value())
		{
			return std::nullopt;
		}
		return updateCamera(frame, *view, reseeded);
	}

private:
	struct Target
	{
		CameraView view = CameraView::Solo;
		std::uint64_t key = 0u;

		bool operator==(const Target& other) const { return view == other.view && key == other.key; }
		bool operator!=(const Target& other) const { return !(*this == other); }
	};

	struct Rig
	{
		dAttackCameraBehaviour::OrbitCameraState state;
		float targetPitchDeg = 0.f;
		float armLength = 0.f;
		float horizontalFovDeg = 0.f;
		ViewRotator boomRotation;
		glm::dvec3 pivotUe{ 0.0 };
	};

	struct Shared
	{
		typename Math::Vector location;
		typename Math::Quat quat;
		ViewRotator rotation;
		bool tracking = false;
		float horizontalFovDeg = 0.f;
	};

	Shared spawnShared() const
	{
		Shared shared;
		shared.rotation = ViewRotator{ m_settings.iso.pitchDeg, m_settings.iso.yawDeg, 0.0 };
		shared.quat = Math::quatOfRotator(shared.rotation.pitchDeg, shared.rotation.yawDeg, shared.rotation.rollDeg);
		shared.horizontalFovDeg = dAttackCameraBehaviour::horizontalFovDeg(
			m_settings.iso.matchSolo ? dAttackCameraBehaviour::kFovDeg : m_settings.iso.framing.fovDeg,
			dAttackCameraBehaviour::kFovAxis, kReferenceAspect);
		return shared;
	}

	void applyBoom(Rig& rig, float aspect) const
	{
		const SoloBoom boom = soloBoom(rig.state, rig.targetPitchDeg, m_settings.orbit, aspect);
		rig.boomRotation = ViewRotator{ -boom.view.pitchDeg, boom.view.yawDeg, 0.0 };
		rig.armLength = boom.armLength;
		if (!isNearlyEqual(rig.horizontalFovDeg, boom.renderedFovDeg))
		{
			rig.horizontalFovDeg = boom.renderedFovDeg;
		}
	}

	void seed(Rig& rig, float aspect) const
	{
		const SoloSeed seeded = soloSeed(m_settings.iso.pitchDeg, m_settings.iso.yawDeg, m_settings.orbit);
		rig.state = seeded.state;
		rig.targetPitchDeg = seeded.targetPitchDeg;
		applyBoom(rig, aspect);
	}

	void integrateRigs(const FrameInput& frame)
	{
		for (auto it = m_rigs.begin(); it != m_rigs.end();)
		{
			const bool present = std::any_of(frame.brawlers.begin(), frame.brawlers.end(),
				[&](const LocalBrawler& brawler) { return brawler.key == it->first; });
			it = present ? std::next(it) : m_rigs.erase(it);
		}
		for (const LocalBrawler& brawler : frame.brawlers)
		{
			auto found = m_rigs.find(brawler.key);
			if (found == m_rigs.end())
			{
				found = m_rigs.emplace(brawler.key, Rig{}).first;
				seed(found->second, frame.aspect);
			}
			Rig& rig = found->second;
			const dAttackCameraBehaviour::OrbitCameraInput input = soloCameraInput(brawler.controls, brawler.ground,
				m_settings.iso.pitchDeg, m_settings.iso.yawDeg, m_settings.invertMouseX, m_settings.orbit);
			rig.targetPitchDeg = input.targetPitchDeg;
			rig.state = dAttackCameraBehaviour::integrate(frame.deltaSeconds, input, m_settings.orbit, rig.state);
			applyBoom(rig, frame.aspect);
			rig.pivotUe = ueCentimetresOfSim(brawler.boomPivot);
		}
	}

	void tickShared(const FrameInput& frame)
	{
		if (!m_shared.has_value())
		{
			return;
		}
		Shared& shared = *m_shared;
		const SharedLens lens = sharedLens(m_settings.iso.matchSolo, m_settings.iso.framing, m_settings.orbit, frame.aspect);
		if (!isNearlyEqual(shared.horizontalFovDeg, lens.renderedFovDegrees))
		{
			shared.horizontalFovDeg = lens.renderedFovDegrees;
		}
		const ViewRotator target{ m_settings.iso.pitchDeg, m_settings.iso.yawDeg, 0.0 };
		if (!rotatorEquals(shared.rotation, target, kRotationEqualsToleranceDeg))
		{
			shared.rotation = target;
			shared.quat = Math::quatOfRotator(target.pitchDeg, target.yawDeg, target.rollDeg);
		}
		typename Math::Points positions;
		for (const LocalBrawler& brawler : frame.brawlers)
		{
			const glm::dvec3 ue = ueCentimetresOfSim(brawler.position);
			Math::add(positions, typename Math::Vector(ue.x, ue.y, ue.z));
		}
		if (frame.brawlers.empty())
		{
			return;
		}
		const GroupFraming<Math> group = frameGroup<Math>(positions, shared.quat, Math::forwardOf(shared.quat), shared.location,
			shared.tracking, frame.deltaSeconds, lens.framing, frame.aspect, m_settings.iso.follow);
		shared.tracking = group.step.tracking;
		if (group.step.tracking)
		{
			shared.location = typename Math::Vector(group.step.position.x, group.step.position.y, group.step.position.z);
		}
	}

	void setViewTarget(const Target& desired)
	{
		if (!m_committed.has_value())
		{
			m_committed = desired;
			return;
		}
		if (m_pending.has_value() && *m_pending == desired)
		{
			return;
		}
		if (desired != *m_committed)
		{
			if (m_settings.viewBlendSeconds > 0.f)
			{
				m_pending = desired;
				m_blendTimeToGo = m_settings.viewBlendSeconds;
			}
			else
			{
				m_committed = desired;
				m_pending.reset();
			}
		}
		else
		{
			m_pending.reset();
		}
	}

	std::optional<ViewPoint> viewPointOf(const Target& target) const
	{
		if (target.view == CameraView::Shared)
		{
			if (!m_shared.has_value())
			{
				return std::nullopt;
			}
			const glm::dvec3 location(m_shared->location.X, m_shared->location.Y, m_shared->location.Z);
			return ViewPoint{ location, m_shared->rotation, m_shared->horizontalFovDeg };
		}
		const auto rig = m_rigs.find(target.key);
		if (rig == m_rigs.end())
		{
			return std::nullopt;
		}
		const orbitCameraView::UeRotatorAxes axes = orbitCameraView::ueRotatorAxes(rig->second.boomRotation.pitchDeg,
			rig->second.boomRotation.yawDeg);
		const glm::dvec3 location = rig->second.pivotUe - axes.x * static_cast<double>(rig->second.armLength);
		return ViewPoint{ location, rig->second.boomRotation, rig->second.horizontalFovDeg };
	}

	std::optional<View> updateCamera(const FrameInput& frame, CameraView mode, bool reseeded)
	{
		bool blending = false;
		std::optional<ViewPoint> point;
		if (m_pending.has_value())
		{
			m_blendTimeToGo -= frame.deltaSeconds;
			const std::optional<ViewPoint> incoming = viewPointOf(*m_pending);
			const std::optional<ViewPoint> outgoing = viewPointOf(*m_committed);
			if (m_blendTimeToGo > 0.f && incoming.has_value() && outgoing.has_value())
			{
				const float blendTime = m_settings.viewBlendSeconds;
				const float weight = (blendTime - m_blendTimeToGo) / blendTime;
				point = blendViewPoints(*outgoing, *incoming, weight);
				blending = true;
			}
			else
			{
				m_committed = m_pending;
				m_pending.reset();
				m_blendTimeToGo = 0.f;
				point = incoming;
			}
		}
		else
		{
			point = viewPointOf(*m_committed);
		}
		if (!point.has_value())
		{
			return std::nullopt;
		}
		View out;
		out.mode = mode;
		out.eye = glm::vec3(simMetresOfUe(point->locationUe));
		out.rotation = orbitCameraView::eyePose(static_cast<float>(-point->rotation.pitchDeg),
			static_cast<float>(point->rotation.yawDeg), 0.f, out.eye).rotation;
		out.horizontalFovDeg = point->horizontalFovDeg;
		out.verticalFovDeg = dAttackCameraBehaviour::verticalFovDeg(point->horizontalFovDeg, frame.aspect);
		const std::optional<Target> shown = m_pending.has_value() ? m_pending : m_committed;
		const auto rig = shown->view == CameraView::Solo ? m_rigs.find(shown->key) : m_rigs.end();
		out.boomLengthMetres = rig != m_rigs.end()
			? static_cast<float>(static_cast<double>(rig->second.armLength) / orbitCameraView::kUeCentimetresPerMetre)
			: 0.f;
		out.blending = blending;
		out.reseeded = reseeded;
		return out;
	}

	Settings m_settings;
	std::map<std::uint64_t, Rig> m_rigs;
	std::optional<Shared> m_shared;
	std::optional<Target> m_committed;
	std::optional<Target> m_pending;
	float m_blendTimeToGo = 0.f;
};
} // namespace brawlerCameraDirector
