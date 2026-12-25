// SPDX-License-Identifier: GPL-2.0 OR MIT

//! DMA-buf subsystem abstractions.

pub mod buf;

pub use buf::{CpuAccess, DmaBuf, DmaBufAttachment, DmaBufMapping, DmaBufVmap};
pub mod dma_fence;

pub use self::dma_fence::{
    DriverFence,
    Fence,
    FenceCallback,
    FenceCallbackRegistration,
    FenceContext,
    FenceContextOps, //
};
