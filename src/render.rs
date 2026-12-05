use crate::model::{Project,Mark};
use tiny_skia::{Paint,PathBuilder,Pixmap,PixmapPaint,Stroke,LineCap,LineJoin,Transform};
fn draw_mark(p:&mut Pixmap,m:&Mark){
    let Some(first)=m.points.first() else{return};
    let mut paint=Paint::default();paint.set_color_rgba8(m.rgba[0],m.rgba[1],m.rgba[2],m.rgba[3]);paint.anti_alias=true;
    if m.points.len()==1 {
        if let Some(path)=PathBuilder::from_circle(first[0],first[1],m.width/2.){
            p.fill_path(&path,&paint,tiny_skia::FillRule::Winding,Transform::identity(),None);
        }
    }else{
        let mut b=PathBuilder::new();b.move_to(first[0],first[1]);
        for pt in &m.points[1..]{b.line_to(pt[0],pt[1]);}
        if let Some(path)=b.finish(){
            let stroke=Stroke{width:m.width,line_cap:LineCap::Round,line_join:LineJoin::Round,..Default::default()};
            p.stroke_path(&path,&paint,&stroke,Transform::identity(),None);
        }
    }
}
pub fn render(project:&Project,time:u32)->Option<Pixmap>{
    let mut canvas=Pixmap::new(project.width,project.height)?;
    for layer in project.layers.iter().rev().filter(|l|l.visible&&l.opacity>0.){
        if let Some(frame)=layer.exposed(time){
            let mut surface=Pixmap::new(project.width,project.height)?;
            for mark in &frame.marks{draw_mark(&mut surface,mark);}
            let paint=PixmapPaint{opacity:layer.opacity,..Default::default()};
            canvas.draw_pixmap(0,0,surface.as_ref(),&paint,Transform::identity(),None);
        }
    }
    Some(canvas)
}
#[cfg(test)]
mod tests{
    use super::*;
    #[test] fn transparent_and_visible(){
        let mut p=Project::default();p.width=32;p.height=32;
        p.layers[0].editable_frame(0).marks.push(Mark{points:vec![[16.,16.]],rgba:[255,0,0,255],width:8.});
        let image=render(&p,0).unwrap();assert_eq!(image.pixel(0,0).unwrap().alpha(),0);
        assert_eq!(image.pixel(16,16).unwrap().red(),255);
        p.layers[0].visible=false;assert_eq!(render(&p,0).unwrap().pixel(16,16).unwrap().alpha(),0);
    }
}
