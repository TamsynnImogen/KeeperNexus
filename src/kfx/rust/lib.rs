// Rust components of Keeper Nexus. See rust_bridge.h and renderer/WorldExtract.h for the C ABI.
#![deny(unsafe_op_in_unsafe_fn)]

mod cloth;
mod creature_mesh;
mod dig_plan;
mod frame_handoff;

#[cfg(feature = "bevy-render")]
mod world_render;
