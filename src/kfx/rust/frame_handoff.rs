use std::sync::{Condvar, Mutex};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum FrameSlot {
    First,
    Second,
}

impl FrameSlot {
    fn from_index(index: i32) -> Option<Self> {
        match index {
            0 => Some(Self::First),
            1 => Some(Self::Second),
            _ => None,
        }
    }

    fn index(self) -> i32 {
        match self {
            Self::First => 0,
            Self::Second => 1,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum State {
    Initializing,
    Idle,
    Queued(FrameSlot),
    Rendering,
    Stopped,
}

pub struct FrameHandoff {
    state: Mutex<State>,
    changed: Condvar,
}

impl FrameHandoff {
    fn new() -> Self {
        Self {
            state: Mutex::new(State::Initializing),
            changed: Condvar::new(),
        }
    }

    fn wait_until(
        &self,
        condition: impl FnMut(&mut State) -> bool,
    ) -> std::sync::MutexGuard<'_, State> {
        self.changed
            .wait_while(self.state.lock().unwrap(), condition)
            .unwrap()
    }

    fn initialized(&self) {
        let mut state = self.state.lock().unwrap();
        if *state == State::Initializing {
            *state = State::Idle;
            self.changed.notify_all();
        }
    }

    fn wait_initialized(&self) {
        drop(self.wait_until(|state| *state == State::Initializing));
    }

    fn wait_idle(&self) {
        drop(self.wait_until(|state| !matches!(*state, State::Idle | State::Stopped)));
    }

    fn is_idle(&self) -> bool {
        *self.state.lock().unwrap() == State::Idle
    }

    fn submit(&self, slot: FrameSlot) -> bool {
        let mut state = self.state.lock().unwrap();
        if *state != State::Idle {
            return false;
        }
        *state = State::Queued(slot);
        self.changed.notify_all();
        true
    }

    fn take(&self) -> Option<FrameSlot> {
        let mut state =
            self.wait_until(|state| !matches!(*state, State::Queued(_) | State::Stopped));
        if let State::Queued(slot) = *state {
            *state = State::Rendering;
            Some(slot)
        } else {
            None
        }
    }

    fn finish(&self) {
        let mut state = self.state.lock().unwrap();
        if *state == State::Rendering {
            // GPU submission has finished. The producer can build the next frame
            // while this worker is still presenting the previous one.
            *state = State::Idle;
            self.changed.notify_all();
        }
    }

    fn stop(&self) {
        *self.state.lock().unwrap() = State::Stopped;
        self.changed.notify_all();
    }
}

// The C++ owner releases this handle after the worker joins. All shared state
// within the handle, including the pending slot, is protected by the Rust mutex.
#[no_mangle]
pub extern "C" fn kfx_frame_handoff_new() -> *mut FrameHandoff {
    Box::into_raw(Box::new(FrameHandoff::new()))
}

#[no_mangle]
pub unsafe extern "C" fn kfx_frame_handoff_free(handoff: *mut FrameHandoff) {
    if !handoff.is_null() {
        drop(unsafe { Box::from_raw(handoff) });
    }
}

#[no_mangle]
pub unsafe extern "C" fn kfx_frame_handoff_initialized(handoff: *const FrameHandoff) {
    unsafe { &*handoff }.initialized();
}

#[no_mangle]
pub unsafe extern "C" fn kfx_frame_handoff_wait_initialized(handoff: *const FrameHandoff) {
    unsafe { &*handoff }.wait_initialized();
}

#[no_mangle]
pub unsafe extern "C" fn kfx_frame_handoff_wait_idle(handoff: *const FrameHandoff) {
    unsafe { &*handoff }.wait_idle();
}

#[no_mangle]
pub unsafe extern "C" fn kfx_frame_handoff_is_idle(handoff: *const FrameHandoff) -> u8 {
    u8::from(unsafe { &*handoff }.is_idle())
}

#[no_mangle]
pub unsafe extern "C" fn kfx_frame_handoff_submit(handoff: *const FrameHandoff, slot: i32) -> u8 {
    u8::from(FrameSlot::from_index(slot).is_some_and(|slot| unsafe { &*handoff }.submit(slot)))
}

#[no_mangle]
pub unsafe extern "C" fn kfx_frame_handoff_take(handoff: *const FrameHandoff) -> i32 {
    unsafe { &*handoff }.take().map_or(-1, FrameSlot::index)
}

#[no_mangle]
pub unsafe extern "C" fn kfx_frame_handoff_finish(handoff: *const FrameHandoff) {
    unsafe { &*handoff }.finish();
}

#[no_mangle]
pub unsafe extern "C" fn kfx_frame_handoff_stop(handoff: *const FrameHandoff) {
    unsafe { &*handoff }.stop();
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn worker_receives_every_slot_in_order() {
        let handoff = FrameHandoff::new();
        std::thread::scope(|scope| {
            scope.spawn(|| {
                handoff.initialized();
                for slot in (0..1000).map(|i| FrameSlot::from_index(i % 2).unwrap()) {
                    assert_eq!(handoff.take(), Some(slot));
                    handoff.finish();
                }
                assert_eq!(handoff.take(), None);
            });
            handoff.wait_initialized();
            for slot in (0..1000).map(|i| FrameSlot::from_index(i % 2).unwrap()) {
                assert!(handoff.submit(slot));
                handoff.wait_idle();
            }
            assert!(handoff.is_idle());
            handoff.stop();
        });
    }

    #[test]
    fn busy_slots_cannot_be_replaced_and_stop_wakes_waiters() {
        let handoff = FrameHandoff::new();
        assert!(!handoff.submit(FrameSlot::First));
        handoff.initialized();
        assert!(handoff.submit(FrameSlot::First));
        assert!(!handoff.submit(FrameSlot::Second));
        assert_eq!(handoff.take(), Some(FrameSlot::First));
        assert!(!handoff.submit(FrameSlot::Second));
        std::thread::scope(|scope| {
            scope.spawn(|| handoff.wait_idle());
            handoff.stop();
        });
        handoff.finish();
        assert!(!handoff.is_idle());
        assert_eq!(handoff.take(), None);
    }
}
