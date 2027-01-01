#include "runtime.hpp"
#include <tge/module/module.hpp>
#include <tge/module/module_id.hpp>
#include <tge/module/run_context.hpp>
#include <tge/module/version.hpp>
#include <gtest/gtest.h>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace
{
using Tge::CRuntime;
using Tge::EFramePhase;
using Tge::IModule;
using Tge::SRunContext;
using Tge::SScheduleEntry;

constexpr float FrameDelta{ 0.01f };

class CCountingModule final : public IModule
{
public:

	explicit CCountingModule(std::string_view name) : m_id{ name, Tge::SVersion{ 1, 0, 0 } } {}
	~CCountingModule() = default;

	uint32_t GetNumUpdates() const { return m_numUpdates; }

	// Tge::IModule
	Tge::IModuleId* GetId() const override { return const_cast<Tge::CModuleId*>(&m_id); }
	Tge::Dependencies GetDependencies() const override { return {}; }
	bool Initialize() override { return true; }
	void Terminate() override {}
	void OnDependencyInitialized(Tge::IModuleId*) override {}
	void OnDependencyTerminating(Tge::IModuleId*) override {}
	void Update(EFramePhase, float) override { ++m_numUpdates; }
	// ~Tge::IModule

private:

	Tge::CModuleId m_id;
	uint32_t       m_numUpdates{ 0u };
};

//////////////////////////////////////////////////////////////////////////
// No files and no threads.
SRunContext MakeContext(std::span<IModule* const> modules, std::span<SScheduleEntry const> schedule)
{
	return SRunContext{ .modules = modules, .schedule = schedule, .noTick = {}, .logsDir = {}, .configDir = {}, .numWorkerThreads = 0u };
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// Negative control: TerminateModules leaving m_schedule as it was, and the second run ticks the module twice a frame.
TEST(Runtime, TicksEachModuleOnceAFrameWhenStartedAgain)
{
	CCountingModule   module{ "A" };
	std::array        modules{ static_cast<IModule*>(&module) };
	std::array const  schedule{ SScheduleEntry{ EFramePhase::Simulate, &module } };
	SRunContext const context{ MakeContext(modules, schedule) };
	CRuntime          runtime;

	ASSERT_TRUE(runtime.Initialize(context));
	runtime.Terminate();
	ASSERT_TRUE(runtime.Initialize(context));

	runtime.Update(FrameDelta);
	EXPECT_EQ(module.GetNumUpdates(), 1u);

	runtime.Terminate();
}

//////////////////////////////////////////////////////////////////////////
// Negative control: as above, and a module that was terminated and never started again is ticked.
TEST(Runtime, TicksNoModuleOfTheRunBefore)
{
	CCountingModule   stays{ "A" };
	CCountingModule   goes{ "B" };
	std::array        both{ static_cast<IModule*>(&stays), static_cast<IModule*>(&goes) };
	std::array const  bothTick{ SScheduleEntry{ EFramePhase::Simulate, &stays }, SScheduleEntry{ EFramePhase::Simulate, &goes } };
	CRuntime          runtime;

	ASSERT_TRUE(runtime.Initialize(MakeContext(both, bothTick)));
	runtime.Terminate();
	ASSERT_TRUE(runtime.Initialize(MakeContext(std::span{ both }.first(1u), std::span{ bothTick }.first(1u))));

	runtime.Update(FrameDelta);
	EXPECT_EQ(stays.GetNumUpdates(), 1u);
	EXPECT_EQ(goes.GetNumUpdates(), 0u);

	runtime.Terminate();
}

//////////////////////////////////////////////////////////////////////////
// Negative control: Initialize leaving m_running as the last run's Quit set it.
TEST(Runtime, CanRunAgainAfterARunThatWasQuit)
{
	CCountingModule   module{ "A" };
	std::array        modules{ static_cast<IModule*>(&module) };
	std::array const  schedule{ SScheduleEntry{ EFramePhase::Simulate, &module } };
	SRunContext const context{ MakeContext(modules, schedule) };
	CRuntime          runtime;

	ASSERT_TRUE(runtime.Initialize(context));
	runtime.Quit();
	ASSERT_FALSE(runtime.CanRun());
	runtime.Terminate();

	ASSERT_TRUE(runtime.Initialize(context));
	EXPECT_TRUE(runtime.CanRun());

	runtime.Terminate();
}
