#pragma once

#include "../include/mhw_ally_api.h"

namespace mhw_ally {

struct LocalPlayerContext;

void SubmitSpawnTickets(LocalPlayerContext& ctx, void* players, const void* hostCreateInfo,
                        void* workingSave, void* hostSave, const MhwAllyLoadoutSpec& spec);
void FillTicketCreateInfoExtras(void* info, void* save);

} // namespace mhw_ally
