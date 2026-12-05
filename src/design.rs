use eframe::egui::{self,Color32,Stroke,CornerRadius,Vec2};
pub const BG:Color32=Color32::from_rgb(20,22,28);
pub const PANEL:Color32=Color32::from_rgb(31,34,42);
pub const GREEN:Color32=Color32::from_rgb(81,225,132);
pub fn apply(ctx:&egui::Context,accent:Color32,radius:u8,scale:f32,light:bool){
    let mut style=(*ctx.style()).clone();
    let mut v=if light{egui::Visuals::light()}else{egui::Visuals::dark()};
    if !light{
        v.panel_fill=PANEL;v.window_fill=PANEL;v.extreme_bg_color=BG;
        v.widgets.inactive.bg_fill=Color32::from_rgb(42,46,56);
        v.widgets.hovered.bg_fill=Color32::from_rgb(57,62,74);
        v.widgets.active.bg_fill=accent.gamma_multiply(0.28);
    }
    v.selection.bg_fill=accent.gamma_multiply(0.30);v.selection.stroke=Stroke::new(1.5,accent);
    for widget in [&mut v.widgets.noninteractive,&mut v.widgets.inactive,&mut v.widgets.hovered,&mut v.widgets.active,&mut v.widgets.open]{
        widget.corner_radius=CornerRadius::same(radius);
    }
    v.window_corner_radius=CornerRadius::same(radius.saturating_add(3));
    style.visuals=v;style.spacing.item_spacing=Vec2::new(7.,6.);
    style.spacing.button_padding=Vec2::new(9.,5.);
    ctx.set_style(style);ctx.set_zoom_factor(scale);
}
