#pragma once
#include <QProcess>
#include <windows.h>

// Each helper belongs to its own non-inheritable Windows job. If the parent
// disappears unexpectedly, Windows closes its job handle and stops the helper.
class WorkerProcess final : public QProcess {
    HANDLE job=nullptr;
public:
    WorkerProcess() {
        connect(this,&QProcess::started,this,[this]{
            job=CreateJobObjectW(nullptr,nullptr);
            if (!job) return;
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
            limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            if (!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof limits)) return;
            HANDLE child=OpenProcess(PROCESS_SET_QUOTA|PROCESS_TERMINATE,FALSE,DWORD(processId()));
            if (child) {
                if (!AssignProcessToJobObject(job,child))
                    qWarning("Windows job unavailable. Using explicit process cleanup.");
                CloseHandle(child);
            }
        });
    }
    ~WorkerProcess() override {
        if (state()!=NotRunning) kill();
        if (job) CloseHandle(job);
        if (state()!=NotRunning) waitForFinished(-1);
    }
};
