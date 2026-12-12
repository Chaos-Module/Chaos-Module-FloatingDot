// SPDX-License-Identifier: Apache-2.0
#![no_std]
#![allow(dead_code)]
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    loop {
        core::hint::spin_loop()
    }
}

mod curved;
mod model;
mod pixels;
use model::{Action, Config, Dock, Edge, Point, SIZES};

fn unpack(b: &[u8; 9]) -> Option<Config> {
    if b[0] > 1 || b[2] > 4 {
        return None;
    }
    let action = |i: usize| Action::ALL.get(b[i] as usize).copied();
    let c = Config {
        enabled: b[0] == 1,
        size: *SIZES.get(b[1] as usize)?,
        opacity: b[2],
        slots: [action(3)?, action(4)?, action(5)?],
        dock: Dock {
            edge: *Edge::ALL.get(b[6] as usize)?,
            offset: u16::from_le_bytes([b[7], b[8]]),
        },
    };
    c.valid().then_some(c)
}
fn pack(c: Config) -> [u8; 9] {
    let [a, b] = c.dock.offset.to_le_bytes();
    [
        c.enabled as u8,
        (c.size - 32 + 4) / 8,
        c.opacity,
        c.slots[0] as u8,
        c.slots[1] as u8,
        c.slots[2] as u8,
        c.dock.edge as u8,
        a,
        b,
    ]
}
#[no_mangle]
pub unsafe extern "C" fn dot_parse(bytes: *const u8, n: u32, out: *mut [u8; 9]) -> i32 {
    if bytes.is_null() || out.is_null() || n > 16 {
        return -22;
    }
    let b = core::slice::from_raw_parts(bytes, n as usize);
    let cfg = match n {
        0 => Some(Config::DEFAULT),
        6 | 9 => {
            let mut copy = pack(Config::DEFAULT);
            copy[..n as usize].copy_from_slice(b);
            unpack(&copy)
        }
        _ => Config::decode(b),
    };
    if let Some(c) = cfg {
        out.write(pack(c));
        0
    } else {
        -22
    }
}
#[no_mangle]
pub unsafe extern "C" fn dot_update(bytes: *mut [u8; 9], op: u32, x: i32, y: i32) -> u32 {
    let Some(mut c) = unpack(&*bytes) else {
        return u32::MAX;
    };
    match op {
        0 => {}
        1 => c.dock = Dock::nearest(Point { x, y }, c.size),
        2 => {
            let Some(a) = Action::ALL.get(y as usize) else {
                return u32::MAX;
            };
            if !c.assign(x as usize, *a) {
                return u32::MAX;
            }
        }
        3 => c.dock = Dock::DEFAULT,
        _ => return u32::MAX,
    }
    bytes.write(pack(c));
    let point = c.anchor();
    point.x as u32 | (point.y as u32) << 16
}

mod fan;
