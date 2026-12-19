// SPDX-License-Identifier: Apache-2.0
// Original Chaos authors, reused by permission. WenHuaYiYang/Chaos-Module
// b2dcd6b9315552d5becce52a2181cc322f8f9a51 supervisor/src/floating_ball.rs (band hit testing, relative slider and duration indicator)

use super::{
    curved,
    model::{self, Action, BandStyle, Config, Point},
    pixels, unpack,
};
use core::ptr;
#[repr(C)]
pub struct Request {
    op: u32,
    value: u32,
    preset: u32,
    x: i32,
    y: i32,
    clock: [u8; 8],
}
#[derive(Clone, Copy)]
struct Slide {
    point: Point,
    coord: i32,
    progress: i32,
    fine: Option<u32>,
    moved: bool,
}
static mut SLIDE: Option<Slide> = None;
static mut PAINTER: pixels::BandPainter = pixels::BandPainter::NEW;
static mut LABEL: [u8; curved::BYTES] = [0; curved::BYTES];

// The current host accepts 1..1200 nit. Map the full arc to that interval.
pub(super) fn progress(value: u32) -> u16 {
    (((value.clamp(1, 1200) - 1) * 1000 + 599) / 1199) as u16
}
unsafe fn input(c: Config, r: &Request) -> u32 {
    let point = Point {
        x: r.x.clamp(0, model::WIDTH - 1),
        y: r.y.clamp(0, model::HEIGHT - 1),
    };
    let sector = c.band_sector(point);
    let pos = c.band_progress(point) as i32;
    if r.op == 4 {
        let center = c.inward_point(0, 0);
        let dx = center.x - point.x;
        let dy = center.y - point.y;
        if dx * dx + dy * dy <= (c.size as i32 / 2).pow(2) {
            return 3;
        }
        return sector.map_or(4, |s| s as u32);
    }
    if r.op == 5 {
        SLIDE = sector.map(|_| Slide {
            point,
            coord: pos,
            progress: progress(r.value) as i32,
            fine: None,
            moved: false,
        });
        return 0;
    }
    if r.op == 9 {
        SLIDE = None;
        return 0;
    }
    let Some(mut s) = (*ptr::addr_of_mut!(SLIDE)).take() else {
        return 0;
    };
    let mut out = 0;
    s.moved |= (point.x - s.point.x).abs().max((point.y - s.point.y).abs()) > 6;
    if r.op == 7 && !s.moved {
        s.fine = Some(r.value);
        s.point = point;
    } else if matches!(r.op, 6 | 8) {
        if let Some(base) = s.fine {
            let origin = c.band_coordinates(s.point);
            let now = c.band_coordinates(point);
            out =
                model::adjusted_brightness(base, (now.y - now.x) - (origin.y - origin.x)).min(1200);
        } else if (pos - s.coord).abs() >= 3 {
            s.progress = (s.progress + pos - s.coord).clamp(0, 1000);
            s.coord = pos;
            out = 1 + (s.progress as u32 * 1199 + 500) / 1000;
        }
    }
    if r.op != 8 {
        SLIDE = Some(s)
    }
    if out == r.value {
        0
    } else {
        out
    }
}
#[no_mangle]
pub unsafe extern "C" fn dot_fan(b: *const [u8; 9], request: *const Request, data: *mut u8) -> u32 {
    let Some(c) = b.as_ref().and_then(unpack) else {
        return 0;
    };
    let Some(r) = request.as_ref() else { return 0 };
    if r.op >= 4 {
        return input(c, r);
    }
    if data.is_null() {
        return 0;
    }
    if r.op == 0 {
        pixels::render_battery(
            &mut *data.cast::<[u8; pixels::BYTES]>(),
            c.opacity,
            (r.value <= 100).then_some(r.value as u8),
        );
        return c.size as u32;
    }
    let kind = match r.op {
        1 => curved::Kind::Main,
        2 => curved::Kind::Duration,
        _ => curved::Kind::Brightness,
    };
    let highlight = match (r.op, r.preset) {
        (2, 0..=2) => Some(r.preset as u8),
        (1, 0..=2) => c
            .slots
            .iter()
            .position(|a| *a == Action::KeepAwake)
            .map(|i| i as u8),
        _ => None,
    };
    let corner = c.corner();
    let out = &mut *data.cast::<[u8; pixels::BAND_BYTES]>();
    let painter = &mut *ptr::addr_of_mut!(PAINTER);
    painter.render(
        out,
        BandStyle {
            corner,
            size: c.size,
            opacity: c.opacity,
            brightness: (r.op == 3).then(|| progress(r.value)),
            highlight,
        },
    );
    let text = &mut *ptr::addr_of_mut!(LABEL);
    let mut clock = [0u8; 6];
    clock.copy_from_slice(&r.clock[..6]);
    let Some(mask) = painter.mask(c.size) else {
        return 0;
    };
    curved::render(
        text,
        curved::Style {
            corner,
            size: c.size,
            slots: c.slots,
            kind,
            clock,
            brightness: r.value,
        },
        mask,
    );
    for (i, &k) in text[curved::PALETTE_BYTES..].iter().enumerate() {
        if k == 0 {
            continue;
        }
        let ink = text[k as usize * 4] as u32;
        let alpha = text[k as usize * 4 + 3] as u32;
        let at = i * 4;
        for j in 0..4 {
            let color = if j == 3 { 255 } else { ink };
            out[at + j] = ((color * alpha + out[at + j] as u32 * (255 - alpha) + 127) / 255) as u8;
        }
    }
    model::band_radii(c.size).1 as u32
        | ((corner.right() as u32) << 8)
        | ((corner.bottom() as u32) << 9)
}
