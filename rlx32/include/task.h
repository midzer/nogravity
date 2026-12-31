//-------------------------------------------------------------------------
/*
Copyright (C) 2026 - No Gravity contributors

This file is part of No Gravity

No Gravity is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.
*/
//-------------------------------------------------------------------------
// Functions that wait for the next frame, for example a menu.
//
// A browser can't wait inside of a function, it has to get back the control
// after every frame. So everything that waits is a coroutine:
//
//   Task<int> AskSomething(void)
//   {
//       int answer = 0;
//       do
//       {
//           ...draw, read the keys...
//           co_await NextFrame();
//       } while (!answer);
//       co_return answer;
//   }
//
//   int answer = co_await AskSomething();
//
// Without the co_await nothing would run at all, so forgetting it is an error.
// TaskRun() runs everything up to the next NextFrame(). It is called for every
// frame, see _stublinux.cpp.
#ifndef __TASK_H
#define __TASK_H

#ifdef __cplusplus
#include <coroutine>
#include <cstdlib>
#include <utility>

struct TaskScheduler
{
	std::coroutine_handle<> current; // What runs now, or continues in the next frame
	bool frameDone;
};

inline TaskScheduler g_cTasks;

template<typename T> class Task;

struct TaskPromiseBase
{
	std::coroutine_handle<> caller;

	struct FinalAwaiter
	{
		bool await_ready() noexcept { return false; }
		template<typename P> void await_suspend(std::coroutine_handle<P> self) noexcept
		{
			g_cTasks.current = self.promise().caller;
		}
		void await_resume() noexcept {}
	};

	std::suspend_always initial_suspend() noexcept { return {}; }
	FinalAwaiter final_suspend() noexcept { return {}; }
	void unhandled_exception() { abort(); }
};

template<typename T> struct TaskPromise : TaskPromiseBase
{
	T value{};
	Task<T> get_return_object();
	void return_value(T v) { value = v; }
	T result() { return value; }
};

template<> struct TaskPromise<void> : TaskPromiseBase
{
	Task<void> get_return_object();
	void return_void() {}
	void result() {}
};

template<typename T> class [[nodiscard]] Task
{
public:
	using promise_type = TaskPromise<T>;
	using Handle = std::coroutine_handle<promise_type>;

	Task() = default;
	explicit Task(Handle h) : handle(h) {}
	Task(Task &&other) noexcept : handle(std::exchange(other.handle, {})) {}
	Task &operator=(Task &&other) noexcept
	{
		std::swap(handle, other.handle);
		return *this;
	}
	~Task()
	{
		if (handle)
			handle.destroy();
	}

	// Start as the outermost task
	void Start() { g_cTasks.current = handle; }

	bool await_ready() { return false; }
	void await_suspend(std::coroutine_handle<> caller)
	{
		handle.promise().caller = caller;
		g_cTasks.current = handle;
	}
	T await_resume() { return handle.promise().result(); }

private:
	Handle handle;
};

template<typename T> Task<T> TaskPromise<T>::get_return_object()
{
	return Task<T>(std::coroutine_handle<TaskPromise<T>>::from_promise(*this));
}

inline Task<void> TaskPromise<void>::get_return_object()
{
	return Task<void>(std::coroutine_handle<TaskPromise<void>>::from_promise(*this));
}

struct [[nodiscard]] NextFrame
{
	bool await_ready() { return false; }
	void await_suspend(std::coroutine_handle<>) { g_cTasks.frameDone = true; }
	void await_resume() {}
};

// Run until the next frame. Returns false when everything has finished.
inline bool TaskRun(void)
{
	g_cTasks.frameDone = false;
	while (g_cTasks.current && !g_cTasks.frameDone)
		g_cTasks.current.resume();
	return (bool)g_cTasks.current;
}

#endif
#endif
