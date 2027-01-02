#pragma once

// -------------------------
// FALLING ENGINE PUBLIC API
// -------------------------
// any header not listed here is internal and can change at any time
 

#include "falling/core/application.h"
#include "falling/core/window_manager.h"

#include "falling/assets/asset_data.h"
#include "falling/assets/asset_handle.h"
#include "falling/assets/asset_manager.h"

#include "falling/entities/components/component.h"
#include "falling/entities/components/transform.h"
#include "falling/entities/entity_manager.h"
#include "falling/entities/tfops.h"

#include "falling/input/input_manager.h"

#include "falling/physics/components/box_collider.h"
#include "falling/physics/components/rigidbody.h"
#include "falling/physics/components/sphere_collider.h"
#include "falling/physics/physics_config.h"
#include "falling/physics/physics_manager.h"

#include "falling/renderer/components/camera.h"
#include "falling/renderer/components/mesh_renderer.h"
#include "falling/renderer/material_compiler.h"
#include "falling/renderer/renderer.h"

#include "falling/scripting/components/script_data.h"
#include "falling/scripting/script_manager.h"

#include "falling/tools/entity_extras.h"

#include "falling/debug/logger.h"
#include "falling/debug/profiler.h"
#include "falling/utils/random.h"
#include "falling/utils/time.h"
#include "falling/utils/uuid.h"
