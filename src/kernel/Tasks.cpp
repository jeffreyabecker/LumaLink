#include "kernel/Tasks.h"

#include <algorithm>

namespace PicoLED
{

Tasks::Tasks(ITaskRuntime* runtime) : runtime_(runtime)
{
}

namespace
{

[[nodiscard]] bool isValidTaskCoreAffinity(const KernelTaskCore coreAffinity)
{
    switch (coreAffinity)
    {
        case KernelTaskCore::Any:
        case KernelTaskCore::Core0:
        case KernelTaskCore::Core1:
            return true;
    }

    return false;
}

} // namespace

void Tasks::setRuntime(ITaskRuntime* runtime)
{
    runtime_ = runtime;
}

bool Tasks::registerTask(KernelTaskRegistration task)
{
    if (task.name.empty() || task.owner.empty() || (!task.hasEntryPoint() && !task.hasTaskFunction()))
    {
        return false;
    }

    if (!isValidTaskCoreAffinity(task.coreAffinity) || findTask(task.name) != nullptr)
    {
        return false;
    }

    registrations_.push_back(std::move(task));
    if (!started_)
    {
        return true;
    }

    KernelTaskRegistration& registeredTask = registrations_.back();
    if (runtime_ == nullptr || !runtime_->start(registeredTask))
    {
        registrations_.pop_back();
        return false;
    }

    return true;
}

bool Tasks::registerTask(std::string name, std::string owner, std::function<void()> taskFunction,
                         const uint32_t stackSizeWords, const uint32_t priority, const KernelTaskCore coreAffinity)
{
    if (!static_cast<bool>(taskFunction))
    {
        return false;
    }

    KernelTaskRegistration task;
    task.name = std::move(name);
    task.owner = std::move(owner);
    task.stackSizeWords = stackSizeWords;
    task.priority = priority;
    task.coreAffinity = coreAffinity;
    task.taskFunction = std::make_unique<KernelTaskRegistration::TaskFunction>(std::move(taskFunction));
    return registerTask(std::move(task));
}

bool Tasks::registerTask(std::string name, std::string owner, std::function<void(std::stop_token)> taskFunction,
                         const uint32_t stackSizeWords, const uint32_t priority, const KernelTaskCore coreAffinity)
{
    if (!static_cast<bool>(taskFunction))
    {
        return false;
    }

    KernelTaskRegistration task;
    task.name = std::move(name);
    task.owner = std::move(owner);
    task.stackSizeWords = stackSizeWords;
    task.priority = priority;
    task.coreAffinity = coreAffinity;
    task.stoppableTaskFunction =
        std::make_unique<KernelTaskRegistration::StoppableTaskFunction>(std::move(taskFunction));
    return registerTask(std::move(task));
}

std::span<const KernelTaskRegistration> Tasks::registrations() const
{
    return std::span<const KernelTaskRegistration>(registrations_.data(), registrations_.size());
}

bool Tasks::hasTask(const std::string_view name) const
{
    return findTask(name) != nullptr;
}

bool Tasks::isTaskStarted(const std::string_view name) const
{
    const KernelTaskRegistration* task = findTask(name);
    return task != nullptr && task->started;
}

bool Tasks::startAll()
{
    if (started_)
    {
        return true;
    }

    for (KernelTaskRegistration& task : registrations_)
    {
        if (task.started)
        {
            continue;
        }

        if (runtime_ == nullptr || !runtime_->start(task))
        {
            return false;
        }
    }

    started_ = true;
    return true;
}

void Tasks::requestStop()
{
    if (runtime_ != nullptr)
    {
        runtime_->requestStop();
    }
}

void Tasks::join()
{
    if (runtime_ != nullptr)
    {
        runtime_->join();
    }
}

bool Tasks::unregisterPendingByOwner(const std::string_view owner)
{
    const std::size_t before = registrations_.size();
    registrations_.erase(std::remove_if(registrations_.begin(), registrations_.end(),
                                        [owner](const KernelTaskRegistration& task)
                                        { return task.owner == owner && !task.started; }),
                         registrations_.end());
    return registrations_.size() != before;
}

KernelTaskRegistration* Tasks::findTask(const std::string_view name)
{
    for (KernelTaskRegistration& task : registrations_)
    {
        if (task.name == name)
        {
            return &task;
        }
    }

    return nullptr;
}

const KernelTaskRegistration* Tasks::findTask(const std::string_view name) const
{
    for (const KernelTaskRegistration& task : registrations_)
    {
        if (task.name == name)
        {
            return &task;
        }
    }

    return nullptr;
}

} // namespace PicoLED