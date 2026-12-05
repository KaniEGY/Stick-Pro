use serde::{Deserialize, Serialize};
use std::{collections::{BTreeMap, BTreeSet}, io::{Read, Write}, path::Path};
pub const MAX_FRAMES:u32=2400;
pub const MAX_LAYERS:usize=64;
pub type Cell=(usize,u32);
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct Mark {
    pub points:Vec<[f32;2]>,
    pub rgba:[u8;4],
    pub width:f32,
}
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Default)]
pub struct Frame { pub marks:Vec<Mark> }
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct Layer {
    pub name:String,
    pub visible:bool,
    pub locked:bool,
    pub opacity:f32,
    pub keys:BTreeMap<u32,Frame>,
}
impl Layer {
    pub fn new(name:impl Into<String>)->Self {
        Self{name:name.into(),visible:true,locked:false,opacity:1.,keys:BTreeMap::new()}
    }
    pub fn exposed(&self,time:u32)->Option<&Frame> {
        self.keys.range(..=time).next_back().map(|(_,f)|f)
    }
    pub fn editable_frame(&mut self,time:u32)->&mut Frame {
        if !self.keys.contains_key(&time){let prior=self.exposed(time).cloned().unwrap_or_default();self.keys.insert(time,prior);}
        self.keys.get_mut(&time).expect("key inserted")
    }
}
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct Project {
    pub schema:u32,
    pub name:String,
    pub width:u32,
    pub height:u32,
    pub fps:u32,
    pub length:u32,
    pub layers:Vec<Layer>,
}
impl Default for Project {
    fn default()->Self{
        let mut ink=Layer::new("Ink");
        ink.keys.insert(0,Frame::default());
        Self{schema:1,name:"Untitled".into(),width:1280,height:720,fps:24,length:48,layers:vec![ink,Layer::new("Background")]}
    }
}
impl Project {
    pub fn valid(&self)->bool {
        self.schema==1 && !self.name.trim().is_empty() && self.name.chars().count()<=128
        && (16..=4096).contains(&self.width) && (16..=4096).contains(&self.height)
        && (1..=60).contains(&self.fps) && (1..=MAX_FRAMES).contains(&self.length)
        && !self.layers.is_empty() && self.layers.len()<=MAX_LAYERS
        && self.layers.iter().all(|l|l.opacity.is_finite()&&(0.0..=1.0).contains(&l.opacity)
            && l.keys.iter().all(|(k,f)|*k<self.length && f.marks.iter().all(|m|
            m.width.is_finite() && (0.1..=512.0).contains(&m.width)
            && !m.points.is_empty() && m.points.iter().flatten().all(|p|p.is_finite()&&p.abs()<=32768.))))
    }
    // Frame deletion is intentionally independent of layer paint lock.
    pub fn delete(&mut self, selected:&BTreeSet<Cell>)->bool {
        let mut changed=false;
        for &(l,t) in selected {
            if let Some(layer)=self.layers.get_mut(l){changed|=layer.keys.remove(&t).is_some();}
        }
        changed
    }
    // Move actual keys atomically, preserving layer and relative spacing.
    // Never overwrite an unselected key or partially move a group.
    pub fn relocate(&mut self, selected:&BTreeSet<Cell>, delta:i32)->Result<BTreeSet<Cell>, &'static str> {
        if delta==0{return Ok(selected.clone())}
        let mut moves=Vec::new();
        for &(l,t) in selected {
            let Some(layer)=self.layers.get(l) else{return Err("Invalid layer")};
            let Some(frame)=layer.keys.get(&t) else{continue};
            let dst=i64::from(t)+i64::from(delta);
            if dst<0||dst>=i64::from(self.length){return Err("Outside timeline")}
            let dst=dst as u32;
            if layer.keys.contains_key(&dst)&&!selected.contains(&(l,dst)){return Err("Destination occupied")}
            moves.push((l,t,dst,frame.clone()));
        }
        if moves.is_empty(){return Err("Select keyframes first")}
        for &(l,t,_,_) in &moves{self.layers[l].keys.remove(&t);}
        let mut next=BTreeSet::new();
        for (l,_,dst,f) in moves{self.layers[l].keys.insert(dst,f);next.insert((l,dst));}
        Ok(next)
    }
    pub fn save(&self,path:&Path)->Result<(),String>{
        if !self.valid(){return Err("Invalid project".into())}
        let parent=path.parent().filter(|p|!p.as_os_str().is_empty()).unwrap_or(Path::new("."));
        let mut tmp=tempfile::NamedTempFile::new_in(parent).map_err(|e|e.to_string())?;
        serde_json::to_writer(&mut tmp,self).map_err(|e|e.to_string())?;
        tmp.flush().map_err(|e|e.to_string())?;
        if tmp.as_file().metadata().map_err(|e|e.to_string())?.len()>64*1024*1024{return Err("Project exceeds 64 MiB".into())}
        tmp.as_file().sync_all().map_err(|e|e.to_string())?;
        tmp.persist(path).map_err(|e|e.to_string())?;
        Ok(())
    }
    pub fn load(path:&Path)->Result<Self,String>{
        const LIMIT:u64=64*1024*1024;
        let file=std::fs::File::open(path).map_err(|e|e.to_string())?;
        if file.metadata().map_err(|e|e.to_string())?.len()>LIMIT{return Err("Project exceeds 64 MiB".into())}
        let mut data=Vec::new();file.take(LIMIT+1).read_to_end(&mut data).map_err(|e|e.to_string())?;
        if data.len() as u64>LIMIT{return Err("Project exceeds 64 MiB".into())}
        let project:Self=serde_json::from_slice(&data).map_err(|e|e.to_string())?;
        if !project.valid(){return Err("Invalid or unsupported project".into())}
        Ok(project)
    }
}
#[cfg(test)]
mod tests{
    use super::*;
    fn sel(c:&[Cell])->BTreeSet<Cell>{c.iter().copied().collect()}
    #[test] fn independent_locked_delete(){
        let mut p=Project::default();p.layers[0].locked=true;
        p.layers[1].keys.insert(0,Frame::default());
        assert!(p.delete(&sel(&[(0,0)])));
        assert!(!p.layers[0].keys.contains_key(&0));assert!(p.layers[1].keys.contains_key(&0));
    }
    #[test] fn group_move_atomic(){
        let mut p=Project::default();
        p.layers[0].keys.insert(2,Frame::default());p.layers[1].keys.insert(2,Frame::default());
        let before=p.clone();
        assert!(p.relocate(&sel(&[(0,0)]),2).is_err());assert_eq!(p,before);
        let next=p.relocate(&sel(&[(0,0),(0,2),(1,2)]),2).unwrap();
        assert_eq!(next,sel(&[(0,2),(0,4),(1,4)]));assert!(!p.layers[0].keys.contains_key(&0));
        let before=p.clone();assert!(p.relocate(&next,-9).is_err());assert_eq!(p,before);
    }
    #[test] fn held_frame_edit_is_independent(){
        let mut l=Layer::new("test");l.keys.insert(0,Frame::default());
        l.editable_frame(4).marks.push(Mark{points:vec![[1.,1.]],rgba:[0,0,0,255],width:3.});
        assert!(l.exposed(3).unwrap().marks.is_empty());assert_eq!(l.exposed(6).unwrap().marks.len(),1);
    }
    #[test] fn invalid_project_name_is_rejected(){
        let mut p=Project::default();p.name="   ".into();assert!(!p.valid());
        p.name="x".repeat(129);assert!(!p.valid());
    }
    #[test] fn roundtrip(){
        let dir=tempfile::tempdir().unwrap();let path=dir.path().join("a.stick");
        let mut p=Project::default();p.save(&path).unwrap();p.name="second".into();p.save(&path).unwrap();
        assert_eq!(Project::load(&path).unwrap(),p);
        std::fs::write(&path,b"not json").unwrap();assert!(Project::load(&path).is_err());
    }
}
