#include "render/RenderCommandQueueDrainer.h"

#include <utility>

namespace lumalink
{

RenderCommandQueueDrainer::RenderCommandQueueDrainer(ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue,
                                                     ApplyCommandFn applyCommand)
    : renderCommandQueue_(renderCommandQueue), applyCommand_(std::move(applyCommand))
{
}

bool RenderCommandQueueDrainer::drain()
{
    RenderCommandBatch commands;
    while (renderCommandQueue_.tryDequeue(commands))
    {
        for (RenderCommandPtr& command : commands)
        {
            if (command == nullptr || !applyCommand_(*command))
            {
                return false;
            }

            command.reset();
        }

        commands.clear();
    }

    return true;
}

} // namespace lumalink
