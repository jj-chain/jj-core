//! SIGTERM and Ctrl+C on Unix. The system passes over both for the first process of a container, unless the program answers them itself:
//! without this a node in a container is asked to end, goes on, and is ended by force when the time is up.
//! On Windows nothing is done here: both end the program as before.
use std::sync::atomic::{AtomicBool, Ordering::SeqCst};

static LOOKED_AT: AtomicBool = AtomicBool::new(false);
static ASKED: AtomicBool = AtomicBool::new(false);

/// From now on both signals end the program at once, with the exit code that a shell shows for them. One that is ignored already stays ignored
pub(crate) fn listen() {
    #[cfg(unix)]
    unsafe {
        for signal in [libc::SIGTERM, libc::SIGINT] {
            let mut old: libc::sigaction = std::mem::zeroed();
            if libc::sigaction(signal, std::ptr::null(), &mut old) != 0 || old.sa_sigaction == libc::SIG_IGN { continue; }
            let mut new: libc::sigaction = std::mem::zeroed();
            new.sa_sigaction = came as extern "C" fn(i32) as libc::sighandler_t;
            new.sa_flags = libc::SA_RESTART;
            libc::sigemptyset(&mut new.sa_mask);
            libc::sigaction(signal, &new, std::ptr::null_mut());
        }
    }
}
/// From now on the first signal is only noted, and the caller looks at `asked` between two pieces of its work. The second one ends the program at once
pub(crate) fn look() { LOOKED_AT.store(true, SeqCst); }
pub(crate) fn asked() -> bool { ASKED.load(SeqCst) }

/// Only what a signal handler may do: two flags and `_exit`
#[cfg(unix)]
extern "C" fn came(signal: i32) {
    if !LOOKED_AT.load(SeqCst) || ASKED.swap(true, SeqCst) { unsafe { libc::_exit(128 + signal) } }
}

#[cfg(all(test, unix))]
mod tests {
    use super::*;
    /// The exit code of a child that does this. Nothing but system calls and the flags above in it: it is a copy of a process with many threads
    fn child(work: fn()) -> i32 {
        unsafe {
            let p = libc::fork();
            assert!(p >= 0);
            if p == 0 { libc::signal(libc::SIGTERM, libc::SIG_DFL); work(); libc::_exit(7) }
            let mut how = 0;
            assert_eq!(libc::waitpid(p, &mut how, 0), p);
            if libc::WIFEXITED(how) { libc::WEXITSTATUS(how) } else { -libc::WTERMSIG(how) }
        }
    }
    fn raise() { unsafe { libc::raise(libc::SIGTERM); } }
    #[test]
    fn a_signal_ends_the_program_at_once_until_somebody_looks_and_the_second_one_always_does() {
        assert_eq!(child(raise), -libc::SIGTERM, "without a handler");
        assert_eq!(child(|| { listen(); raise(); }), 128 + libc::SIGTERM, "nobody looks yet");
        assert_eq!(child(|| { listen(); look(); if asked() { return; } raise(); if asked() { unsafe { libc::_exit(3) } } }), 3, "it is noted, and the work goes on to its end");
        assert_eq!(child(|| { listen(); look(); raise(); raise(); }), 128 + libc::SIGTERM, "the second one");
        assert_eq!(child(|| { unsafe { libc::signal(libc::SIGTERM, libc::SIG_IGN); } listen(); raise(); }), 7, "one that was ignored stays ignored");
    }
}
