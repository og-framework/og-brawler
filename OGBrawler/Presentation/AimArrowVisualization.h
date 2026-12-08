#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include "glm/geometric.hpp"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "OGBrawler/Attacks/Radial/DAttackVisualizationUtils.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

// [og-brawler-feature-separation A27] The core's aim arrow: the aim line and the move-direction line,
// the two draws of the aim indicator that show only the input (design OQ5: the arrow is the core's,
// the circle is the radial's). Their draw calls moved here from
// dAttackAimVisualization::detail::drawAimIndicator verbatim, but for the two radii, which are
// parameters. The indicator's frame and radii are the radial's: brawlerRadial::aimArrowFrame gives
// today's values. dAttackAimVisualization::visualize still draws the whole indicator, arrow included,
// for its direct callers; brawlerPresentation::visualizeBrawler draws the circle in the radial's
// group and this arrow in the core's.
namespace aimArrowVisualization
{

// The aim indicator's frame and radii, as dAttackAimVisualization::visualize computes them.
struct Frame
{
	glm::vec3 rootTranslation;
	glm::vec3 indicatorUp;
	float outerRadius;
	float innerRadius;
};

namespace detail
{

template <typename IndicatorRendererType>
void drawAimArrow(IndicatorRendererType rendererFunctor,
	const glm::vec3& aimDirection,
	const glm::vec3& rootTranslation,
	float outerRadius)
{
	rendererFunctor.drawLine(rootTranslation - aimDirection * 0.3f, rootTranslation + aimDirection * outerRadius, 1, 0.01f);
}

template <typename IndicatorRendererType>
void drawMoveDirection(IndicatorRendererType rendererFunctor,
	const glm::vec2& moveStick,
	const glm::vec3& moveDirectionWorld,
	const glm::vec3& rootTranslation,
	float innerRadius)
{
	// moveDirectionWorld normalized — retained for the yellow move-direction line below.
	const glm::vec3 moveDirection = glm::normalize(glm::vec3(moveDirectionWorld));

	if (glm::length(moveStick) > 0.0001f)
		rendererFunctor.drawLine(rootTranslation - moveDirection*0.15f, rootTranslation + moveDirection * innerRadius * 0.4f, 3, 0.01f);
}

}

// The arrow in the indicator's frame: the same transform and the same local inputs as
// dAttackAimVisualization::visualize gives the indicator.
template <typename RendererFunctorType>
void visualize(RendererFunctorType rendererFunctor,
	const glm::vec3& aimDirection,
	const glm::vec2& moveStick,
	const glm::vec3& moveDirectionWorld,
	const Frame& frame)
{
	const bool worldAligned = dAttackVisualizationUtils::drawsWorldAligned(frame.indicatorUp);
	const glm::vec3 indicatorAim = worldAligned
		? aimDirection
		: dAttackVisualizationUtils::localHeading(frame.indicatorUp, aimDirection);
	const glm::vec3 indicatorMove = worldAligned
		? moveDirectionWorld
		: dAttackVisualizationUtils::localHeading(frame.indicatorUp, moveDirectionWorld);

	dAttackVisualizationUtils::drawInIndicatorFrame(rendererFunctor, frame.rootTranslation, frame.indicatorUp,
		[&](auto indicatorRenderer) {
			detail::drawAimArrow(indicatorRenderer, indicatorAim, frame.rootTranslation, frame.outerRadius);
			detail::drawMoveDirection(indicatorRenderer, moveStick, indicatorMove, frame.rootTranslation, frame.innerRadius);
		});
}

}

OGSIM_OPTIMIZE_ON
