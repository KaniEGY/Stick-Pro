use crate::{model::Project,render};
use std::{path::{Path,PathBuf},sync::atomic::{AtomicBool,Ordering}};
pub fn export_png_sequence<F>(project:&Project,parent:&Path,cancel:&AtomicBool,mut progress:F)->Result<PathBuf,String>
where F:FnMut(u32)->bool{
 if !project.valid(){return Err("Project is invalid".into())}
 let mut output=None;
 for index in 1..=999{
  let name=if index==1{"StickPro_Frames".to_owned()}else{format!("StickPro_Frames_{index}")};
  let candidate=parent.join(name);
  match std::fs::create_dir(&candidate){
   Ok(())=>{output=Some(candidate);break},
   Err(e) if e.kind()==std::io::ErrorKind::AlreadyExists=>continue,
   Err(e)=>return Err(e.to_string()),
  }
 }
 let output=output.ok_or("Could not create a unique export folder")?;
 for frame in 0..project.length{
  if cancel.load(Ordering::Relaxed){return Err("Export cancelled".into())}
  let image=render::render(project,frame).ok_or_else(||format!("Could not render frame {}",frame+1))?;
  let path=output.join(format!("frame_{:04}.png",frame+1));
  image.save_png(&path).map_err(|e|format!("Frame {}: {e}",frame+1))?;
  if !progress(frame+1){return Err("Export worker disconnected".into())}
 }
 Ok(output)
}
#[cfg(test)]
mod tests{
 use super::*;
 #[test]fn exports_all_frames_and_never_overwrites(){
  let dir=tempfile::tempdir().unwrap();let mut p=Project::default();p.width=16;p.height=16;p.length=3;
  let cancel=AtomicBool::new(false);let mut progress=Vec::new();
  let first=export_png_sequence(&p,dir.path(),&cancel,|n|{progress.push(n);true}).unwrap();
  assert_eq!(progress,vec![1,2,3]);
  for n in 1..=3{assert!(first.join(format!("frame_{n:04}.png")).is_file());}
  let second=export_png_sequence(&p,dir.path(),&cancel,|_|true).unwrap();
  assert_ne!(first,second);assert!(second.join("frame_0003.png").is_file());
 }
 #[test]fn atomic_cancellation_stops_after_current_frame(){
  let dir=tempfile::tempdir().unwrap();let mut p=Project::default();p.width=16;p.height=16;p.length=5;
  let cancel=AtomicBool::new(false);
  let result=export_png_sequence(&p,dir.path(),&cancel,|n|{if n==1{cancel.store(true,Ordering::Relaxed);}true});
  assert_eq!(result.unwrap_err(),"Export cancelled");
 }
 #[test]fn disconnected_progress_stops_the_sequence(){
  let dir=tempfile::tempdir().unwrap();let mut p=Project::default();p.width=16;p.height=16;p.length=5;
  let cancel=AtomicBool::new(false);let result=export_png_sequence(&p,dir.path(),&cancel,|_|false);
  assert_eq!(result.unwrap_err(),"Export worker disconnected");
 }
}
