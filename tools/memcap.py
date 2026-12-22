"""Run a command in a Windows job object: a hard limit on the memory each of its processes may commit, a limit on their
sum, and a timeout. The 64-bit build is only ever started through this: a 32-bit process runs out of address space by
itself, a 64-bit one with a runaway allocation takes the machine's memory (it has: 34 GB). Under the limit that
allocation fails instead, where it is made.

  python tools/memcap.py [--mb 2048] [--timeout 300] -- COMMAND ...

Linux (the exes run under Wine) has no job object: the memory resident in the command's session is added up five times a
second and the session is killed over the limit. A weaker cap: an allocation that is never touched does not count.

The job ends with this process (kill on close), and only holds what it started. Exit: the command's; 124 on timeout."""
import argparse
import ctypes
import os
import signal
import subprocess
import sys
import tempfile
import time
from ctypes import wintypes

LIMIT_MB = 2048


class _Basic(ctypes.Structure):
    _fields_ = [("PerProcessUserTimeLimit", ctypes.c_int64), ("PerJobUserTimeLimit", ctypes.c_int64),
                ("LimitFlags", wintypes.DWORD), ("MinimumWorkingSetSize", ctypes.c_size_t),
                ("MaximumWorkingSetSize", ctypes.c_size_t), ("ActiveProcessLimit", wintypes.DWORD),
                ("Affinity", ctypes.c_size_t), ("PriorityClass", wintypes.DWORD), ("SchedulingClass", wintypes.DWORD)]


class _Extended(ctypes.Structure):
    _fields_ = [("Basic", _Basic), ("IoInfo", ctypes.c_uint64 * 6), ("ProcessMemoryLimit", ctypes.c_size_t),
                ("JobMemoryLimit", ctypes.c_size_t), ("PeakProcessMemoryUsed", ctypes.c_size_t),
                ("PeakJobMemoryUsed", ctypes.c_size_t)]


PROCESS_MEMORY, JOB_MEMORY, KILL_ON_JOB_CLOSE = 0x100, 0x200, 0x2000
EXTENDED = 9
CREATE_SUSPENDED = 0x4


def run(cmd, timeout, mb=None, **popen):
    """subprocess.run under the limits. Returns a CompletedProcess with .peak_mb (the largest process's commit) and
    .timed_out. Never runs the command uncapped: if the job cannot be made or joined, the process dies suspended."""
    mb = mb or LIMIT_MB
    if os.name != "nt":
        return run_polled(cmd, timeout, mb, **popen)
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateJobObjectW.restype = wintypes.HANDLE
    k.SetInformationJobObject.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD]
    k.QueryInformationJobObject.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD,
                                            ctypes.c_void_p]
    k.AssignProcessToJobObject.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
    k.TerminateJobObject.argtypes = [wintypes.HANDLE, wintypes.UINT]
    k.CloseHandle.argtypes = [wintypes.HANDLE]
    nt = ctypes.WinDLL("ntdll")
    nt.NtResumeProcess.argtypes = [wintypes.HANDLE]

    job = k.CreateJobObjectW(None, None)
    if not job:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        info = _Extended()
        info.Basic.LimitFlags = PROCESS_MEMORY | JOB_MEMORY | KILL_ON_JOB_CLOSE
        info.ProcessMemoryLimit = mb << 20
        info.JobMemoryLimit = (mb + mb // 2) << 20
        if not k.SetInformationJobObject(job, EXTENDED, ctypes.byref(info), ctypes.sizeof(info)):
            raise ctypes.WinError(ctypes.get_last_error())
        p = subprocess.Popen(cmd, creationflags=CREATE_SUSPENDED, **popen)
        if not k.AssignProcessToJobObject(job, int(p._handle)):
            error = ctypes.get_last_error()
            p.kill()
            raise ctypes.WinError(error)
        nt.NtResumeProcess(int(p._handle))
        timed_out = False
        try:
            out, err = p.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            timed_out = True
            k.TerminateJobObject(job, 124)
            out, err = p.communicate()
        except BaseException:
            k.TerminateJobObject(job, 1)
            raise
        done = subprocess.CompletedProcess(cmd, 124 if timed_out else p.returncode, out, err)
        done.timed_out = timed_out
        k.QueryInformationJobObject(job, EXTENDED, ctypes.byref(info), ctypes.sizeof(info), None)
        done.peak_mb = info.PeakProcessMemoryUsed >> 20
        return done
    finally:
        k.CloseHandle(job)


def session_rss_mb(session):
    """Resident memory of the processes of a session: (the largest, the sum), in MB."""
    sizes = []
    for d in os.listdir("/proc"):
        if not d.isdigit():
            continue
        try:
            if os.getsid(int(d)) != session:
                continue
            with open(f"/proc/{d}/statm") as f:
                sizes.append(int(f.read().split()[1]) * os.sysconf("SC_PAGE_SIZE") >> 20)
        except OSError:
            pass  # it ended meanwhile
    return max(sizes, default=0), sum(sizes)


def run_polled(cmd, timeout, mb, **popen):
    # Pipes go to files: a process Wine starts beside the command can keep a pipe open after it ends.
    text = popen.pop("text", False)
    errors = popen.pop("errors", "strict")
    files = {k: tempfile.TemporaryFile() for k in ("stdout", "stderr") if popen.get(k) == subprocess.PIPE}
    popen.update(files)
    p = subprocess.Popen(cmd, start_new_session=True, **popen)
    peak, timed_out, end = 0, False, time.time() + timeout
    try:
        while p.poll() is None:
            largest, total = session_rss_mb(p.pid)
            peak = max(peak, largest)
            timed_out = time.time() > end
            if timed_out or largest > mb or total > mb + mb // 2:
                break
            time.sleep(0.2)
    finally:
        if p.poll() is None:
            os.killpg(p.pid, signal.SIGKILL)
        p.wait()
    out = {}
    for k, f in files.items():
        f.seek(0)
        out[k] = f.read().decode(errors=errors) if text else f.read()
        f.close()
    done = subprocess.CompletedProcess(cmd, 124 if timed_out else p.returncode, out.get("stdout"), out.get("stderr"))
    done.timed_out, done.peak_mb = timed_out, peak
    return done


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--mb", type=int, default=LIMIT_MB)
    ap.add_argument("--timeout", type=float, default=300)
    ap.add_argument("cmd", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    cmd = a.cmd[1:] if a.cmd[:1] == ["--"] else a.cmd
    if not cmd:
        ap.error("no command")
    p = run(cmd, a.timeout, a.mb)
    print(f"memcap: exit {p.returncode}, peak {p.peak_mb} MB of {a.mb}" + (", TIMED OUT" if p.timed_out else ""),
          file=sys.stderr)
    return p.returncode


if __name__ == "__main__":
    sys.exit(main())
