#pragma once
#include "Models.h"
namespace weekend
{
	PlanResult generatePlans(const UserRequest& request, const std::vector<Candidate>& candidates, const RouteEvaluator& evaluate);
}
