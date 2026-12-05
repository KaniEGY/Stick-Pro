//! Independent brush geometry. All coordinates are in document pixels.
use crate::model::Mark;
pub fn push_point(mark:&mut Mark,raw:[f32;2],smoothing:f32){
    if !raw.iter().all(|v|v.is_finite()) || mark.points.len()>=100000{return}
    let Some(&last)=mark.points.last() else {mark.points.push(raw);return};
    let strength=smoothing.clamp(0.,0.95);
    let p=[last[0]+(raw[0]-last[0])*(1.-strength),last[1]+(raw[1]-last[1])*(1.-strength)];
    if (p[0]-last[0]).hypot(p[1]-last[1])>=0.15{mark.points.push(p);}
}
pub fn finish(mark:&mut Mark,raw:[f32;2]){
    if raw.iter().all(|v|v.is_finite())&&mark.points.last()!=Some(&raw)&&mark.points.len()<100000{mark.points.push(raw);}
}
pub fn segment_distance(p:[f32;2],a:[f32;2],b:[f32;2])->f32{
    let v=[b[0]-a[0],b[1]-a[1]];let den=v[0]*v[0]+v[1]*v[1];
    let t=if den>0.{(((p[0]-a[0])*v[0]+(p[1]-a[1])*v[1])/den).clamp(0.,1.)}else{0.};
    (p[0]-a[0]-t*v[0]).hypot(p[1]-a[1]-t*v[1])
}
pub fn hits(m:&Mark,p:[f32;2],radius:f32)->bool{
    let radius=radius+m.width/2.;
    m.points.iter().any(|q|(q[0]-p[0]).hypot(q[1]-p[1])<=radius)||
    m.points.windows(2).any(|w|segment_distance(p,w[0],w[1])<=radius)
}
#[cfg(test)]
mod tests{
    use super::*;
    fn mark()->Mark{Mark{points:vec![[0.,0.]],rgba:[0,0,0,255],width:2.}}
    #[test]fn smoothing_and_endpoint(){
        let mut m=mark();push_point(&mut m,[10.,0.],0.5);assert_eq!(m.points[1],[5.,0.]);
        finish(&mut m,[10.,0.]);assert_eq!(m.points.last(),Some(&[10.,0.]));
        assert!(hits(&m,[8.,1.],0.));assert!(!hits(&m,[8.,5.],1.));
    }
    #[test]fn invalid_input_ignored(){let mut m=mark();push_point(&mut m,[f32::NAN,0.],0.);assert_eq!(m.points.len(),1);}
}
