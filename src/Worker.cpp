#include "Worker.h"

#include <Message.h>


void
RunOnUi(const BMessenger& target, std::function<void()> fn)
{
	BMessage message(kMsgRunOnUi);
	std::function<void()>* heap = new std::function<void()>(std::move(fn));
	message.AddPointer("fn", heap);
	if (target.SendMessage(&message) != B_OK)
		delete heap;
}


void
HandleRunOnUi(BMessage* message)
{
	std::function<void()>* fn;
	if (message->FindPointer("fn", (void**)&fn) != B_OK || fn == nullptr)
		return;
	(*fn)();
	delete fn;
}


Worker::Worker(int threads)
	:
	fQuit(false)
{
	for (int i = 0; i < threads; i++)
		fThreads.emplace_back([this]() { _Run(); });
}


Worker::~Worker()
{
	{
		std::lock_guard<std::mutex> lock(fLock);
		fQuit = true;
		fJobs.clear();
	}
	fWake.notify_all();
	for (std::thread& thread : fThreads)
		thread.join();
}


void
Worker::Post(std::function<void()> job, bool front)
{
	{
		std::lock_guard<std::mutex> lock(fLock);
		if (front)
			fJobs.push_front(std::move(job));
		else
			fJobs.push_back(std::move(job));
	}
	fWake.notify_one();
}


void
Worker::Clear()
{
	std::lock_guard<std::mutex> lock(fLock);
	fJobs.clear();
}


void
Worker::_Run()
{
	while (true) {
		std::function<void()> job;
		{
			std::unique_lock<std::mutex> lock(fLock);
			fWake.wait(lock, [this]() { return fQuit || !fJobs.empty(); });
			if (fQuit)
				return;
			job = std::move(fJobs.front());
			fJobs.pop_front();
		}
		job();
	}
}
