use crate::model::{Layer,Project};
use std::mem::size_of;
#[derive(Clone,PartialEq)]
pub(crate) struct Meta { schema:u32,name:String,width:u32,height:u32,fps:u32,length:u32 }
impl From<&Project> for Meta {
 fn from(p:&Project)->Self{Self{schema:p.schema,name:p.name.clone(),width:p.width,height:p.height,fps:p.fps,length:p.length}}
}
impl Meta {
 fn apply(&self,p:&mut Project){p.schema=self.schema;p.name=self.name.clone();p.width=self.width;p.height=self.height;p.fps=self.fps;p.length=self.length;}
 fn bytes(&self)->usize{size_of::<Self>().saturating_add(self.name.len())}
}
pub(crate) enum HistoryEntry {
 Delta{before_meta:Meta,after_meta:Meta,before_layers:Vec<(usize,Layer)>,after_layers:Vec<(usize,Layer)>},
 Structure{before:Project,after:Project},
}
impl HistoryEntry {
 pub(crate) fn between(before:Project,after:&Project)->Option<Self>{
  if before==*after{return None}
  if before.layers.len()!=after.layers.len(){return Some(Self::Structure{before,after:after.clone()});}
  let before_meta=Meta::from(&before);let after_meta=Meta::from(after);
  let mut before_layers=Vec::new();let mut after_layers=Vec::new();
  for (i,(a,b)) in before.layers.iter().zip(&after.layers).enumerate(){if a!=b{before_layers.push((i,a.clone()));after_layers.push((i,b.clone()));}}
  Some(Self::Delta{before_meta,after_meta,before_layers,after_layers})
 }
 pub(crate) fn apply_before(&self,p:&mut Project){self.apply(p,false)}
 pub(crate) fn apply_after(&self,p:&mut Project){self.apply(p,true)}
 fn apply(&self,p:&mut Project,forward:bool){
  match self{
   Self::Structure{before,after}=>*p=if forward{after.clone()}else{before.clone()},
   Self::Delta{before_meta,after_meta,before_layers,after_layers}=>{
    if forward{after_meta.apply(p)}else{before_meta.apply(p)}
    for (i,layer) in if forward{after_layers}else{before_layers}{if let Some(slot)=p.layers.get_mut(*i){*slot=layer.clone();}}
   }
  }
 }
 pub(crate) fn estimated_bytes(&self)->usize{
  match self{
   Self::Structure{before,after}=>project_bytes(before).saturating_add(project_bytes(after)),
   Self::Delta{before_meta,after_meta,before_layers,after_layers}=>before_meta.bytes().saturating_add(after_meta.bytes())
    .saturating_add(before_layers.iter().map(|(_,l)|layer_bytes(l)).sum::<usize>())
    .saturating_add(after_layers.iter().map(|(_,l)|layer_bytes(l)).sum::<usize>()),
  }
 }
}
fn layer_bytes(l:&Layer)->usize{
 let mut n=size_of::<Layer>().saturating_add(l.name.len());
 for frame in l.keys.values(){n=n.saturating_add(48);for mark in &frame.marks{n=n.saturating_add(64).saturating_add(mark.points.len().saturating_mul(size_of::<[f32;2]>()));}}
 n
}
fn project_bytes(p:&Project)->usize{size_of::<Project>().saturating_add(p.name.len()).saturating_add(p.layers.iter().map(layer_bytes).sum::<usize>())}
#[cfg(test)]
mod tests{
 use super::*;use crate::model::Frame;
 #[test]fn delta_undo_redo_restores_layer_and_metadata(){
  let before=Project::default();let mut after=before.clone();after.fps=30;after.layers[0].keys.insert(3,Frame::default());
  let entry=HistoryEntry::between(before.clone(),&after).unwrap();let mut current=after.clone();
  entry.apply_before(&mut current);assert_eq!(current,before);entry.apply_after(&mut current);assert_eq!(current,after);
 }
 #[test]fn layer_structure_uses_safe_full_snapshot(){
  let before=Project::default();let mut after=before.clone();after.layers.push(Layer::new("New layer"));
  let entry=HistoryEntry::between(before.clone(),&after).unwrap();let mut current=after.clone();
  entry.apply_before(&mut current);assert_eq!(current,before);entry.apply_after(&mut current);assert_eq!(current,after);
 }
 #[test]fn metadata_only_edit_has_small_history(){
  let before=Project::default();let mut after=before.clone();after.fps=60;
  assert!(HistoryEntry::between(before,&after).unwrap().estimated_bytes()<4096);
 }
}
