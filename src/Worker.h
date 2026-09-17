#ifndef RBLUESKY_WORKER_H
#define RBLUESKY_WORKER_H

#include <Messenger.h>

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

// Message a window handles by running (and deleting) the std::function
// pointer it carries. RunOnUi() is how worker threads hand results back.
static const uint32 kMsgRunOnUi = 'rnui';

void RunOnUi(const BMessenger& target, std::function<void()> fn);
// Call from the target's MessageReceived for kMsgRunOnUi.
void HandleRunOnUi(BMessage* message);

// A fixed pool of threads draining a FIFO of jobs. Clear() drops the jobs that
// have not started yet.
class Worker {
public:
						Worker(int threads);
						~Worker();

	void				Post(std::function<void()> job, bool front = false);
	void				Clear();

private:
	void				_Run();

	std::mutex			fLock;
	std::condition_variable fWake;
	std::deque<std::function<void()> > fJobs;
	std::vector<std::thread> fThreads;
	bool				fQuit;
};

#endif
