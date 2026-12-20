#ifndef APPCONTEXT_H
#define APPCONTEXT_H

#include "../../internal/pkg/cron/cron_scheduler.h"

class AppContext {
public:
    static AppContext& instance() {
        static AppContext ctx;
        return ctx;
    }

    void setScheduler(CronScheduler* scheduler) { m_scheduler = scheduler; }
    CronScheduler* scheduler() const { return m_scheduler; }

private:
    AppContext() = default;
    CronScheduler* m_scheduler = nullptr;
};

#endif // APPCONTEXT_H
