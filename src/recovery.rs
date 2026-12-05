use crate::model::Project;
use serde::{Deserialize,Serialize};
use std::{io::{Read,Write},path::{Path,PathBuf},time::{SystemTime,UNIX_EPOCH}};
const LIMIT:u64=64*1024*1024;
#[derive(Clone,Serialize,Deserialize)]
pub struct Snapshot{pub schema:u32,pub project:Project,pub original_path:Option<String>,pub saved_at:u64}
pub fn default_path()->Option<PathBuf>{
 let root=if cfg!(target_os="windows"){std::env::var_os("LOCALAPPDATA").or_else(||std::env::var_os("APPDATA")).map(PathBuf::from)}
 else if cfg!(target_os="macos"){std::env::var_os("HOME").map(|h|PathBuf::from(h).join("Library").join("Application Support"))}
 else{std::env::var_os("XDG_DATA_HOME").map(PathBuf::from).or_else(||std::env::var_os("HOME").map(|h|PathBuf::from(h).join(".local").join("share")))};
 root.map(|p|p.join("StickPro").join("recovery.json"))
}
pub fn save(path:&Path,project:&Project,original_path:Option<String>)->Result<(),String>{
 if !project.valid(){return Err("Recovery snapshot failed validation".into())}
 let parent=path.parent().ok_or("Recovery path has no parent directory")?;
 std::fs::create_dir_all(parent).map_err(|e|e.to_string())?;
 let mut tmp=tempfile::NamedTempFile::new_in(parent).map_err(|e|e.to_string())?;
 let saved_at=SystemTime::now().duration_since(UNIX_EPOCH).unwrap_or_default().as_secs();
 let snapshot=Snapshot{schema:1,project:project.clone(),original_path,saved_at};
 serde_json::to_writer(&mut tmp,&snapshot).map_err(|e|e.to_string())?;tmp.flush().map_err(|e|e.to_string())?;
 if tmp.as_file().metadata().map_err(|e|e.to_string())?.len()>LIMIT{return Err("Recovery snapshot exceeds 64 MiB".into())}
 tmp.as_file().sync_all().map_err(|e|e.to_string())?;tmp.persist(path).map_err(|e|e.to_string())?;Ok(())
}
pub fn load(path:&Path)->Result<Option<Snapshot>,String>{
 if !path.exists(){return Ok(None)}
 let file=std::fs::File::open(path).map_err(|e|e.to_string())?;
 if file.metadata().map_err(|e|e.to_string())?.len()>LIMIT{return Err("Recovery snapshot exceeds 64 MiB".into())}
 let mut bytes=Vec::new();file.take(LIMIT+1).read_to_end(&mut bytes).map_err(|e|e.to_string())?;
 if bytes.len() as u64>LIMIT{return Err("Recovery snapshot exceeds 64 MiB".into())}
 let snapshot:Snapshot=serde_json::from_slice(&bytes).map_err(|e|e.to_string())?;
 if snapshot.schema!=1||!snapshot.project.valid(){return Err("Recovery snapshot is invalid or unsupported".into())}
 Ok(Some(snapshot))
}
pub fn remove(path:Option<&Path>){
 if let Some(path)=path{match std::fs::remove_file(path){Ok(())=>{},Err(e) if e.kind()==std::io::ErrorKind::NotFound=>{},Err(_)=>{}}}
}
#[cfg(test)]
mod tests{
 use super::*;
 #[test]fn recovery_round_trip_and_cleanup(){
  let dir=tempfile::tempdir().unwrap();let path=dir.path().join("recovery.json");let p=Project::default();
  save(&path,&p,Some("original.stick".into())).unwrap();
  let mut updated=p.clone();updated.name="Updated".into();save(&path,&updated,Some("original.stick".into())).unwrap();
  let loaded=load(&path).unwrap().unwrap();
  assert_eq!(loaded.project,updated);assert_eq!(loaded.original_path.as_deref(),Some("original.stick"));
  remove(Some(&path));assert!(load(&path).unwrap().is_none());
 }
 #[test]fn invalid_recovery_is_not_loaded(){
  let dir=tempfile::tempdir().unwrap();let path=dir.path().join("recovery.json");
  std::fs::write(&path,b"not json").unwrap();assert!(load(&path).is_err());
 }
}
