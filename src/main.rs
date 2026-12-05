#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]
mod model;
mod render;
mod brush;
mod design;
mod history;
mod recovery;
mod export;
use design::{BG,GREEN};
use eframe::egui::{self,Color32,Pos2,Rect,RichText,Stroke,Sense,Vec2,StrokeKind};
use model::{Project,Layer,Frame,Mark,Cell,MAX_FRAMES,MAX_LAYERS};
use history::HistoryEntry;
use std::{collections::BTreeSet,path::PathBuf,time::{Instant,Duration},sync::{Arc,atomic::{AtomicBool,Ordering},mpsc::{self,Receiver,TryRecvError}}};
#[derive(Clone,Copy,PartialEq,Debug)]
enum Tool{Pen,Marker,Eraser,Line,Rectangle,Ellipse,Hand}
const TOOLS:[(Tool,&str);7]=[(Tool::Pen,"Pen (B)"),(Tool::Marker,"Marker (M)"),(Tool::Eraser,"Eraser (E)"),(Tool::Line,"Line (L)"),(Tool::Rectangle,"Rectangle (R)"),(Tool::Ellipse,"Ellipse (O)"),(Tool::Hand,"Pan (H)")];
#[derive(Clone,Copy,PartialEq)]
enum Mode{Draw,Animate}
#[derive(Clone)]
struct ProjectSettingsDraft{name:String,width:u32,height:u32,fps:u32,length:u32}
impl From<&Project> for ProjectSettingsDraft{
    fn from(p:&Project)->Self{Self{name:p.name.clone(),width:p.width,height:p.height,fps:p.fps,length:p.length}}
}
enum ExportMessage{Progress(u32),Finished(Result<PathBuf,String>)}
struct ExportJob{receiver:Receiver<ExportMessage>,completed:u32,total:u32,cancel:Arc<AtomicBool>}
struct App{
    p:Project, path:Option<PathBuf>, layer:usize,time:u32, selected:BTreeSet<Cell>,
    undo:Vec<HistoryEntry>,redo:Vec<HistoryEntry>, dirty:bool, mode:Mode,tool:Tool,
    color:Color32,accent:Color32,width:f32,opacity:f32,zoom:f32,pan:Vec2,
    draft:Option<Mark>, erase_before:Option<Project>,play:bool,last_tick:Instant,
    onion:bool,settings:bool,status:String,drag:Option<Cell>,drag_shift:i32,
    cell_width:f32,timeline_height:f32,layer_width:f32,pending_new:bool,pending_close:bool,allow_close:bool,drag_distance:f32,last_theme:Option<(Color32,u8,u32,bool)>, smoothing:f32, radius:u8, ui_scale:f32, light:bool, stroke_end:Option<[f32;2]>, recovery_file:Option<PathBuf>, recovery:Option<recovery::Snapshot>, pending_recovery:bool, autosave_last:Instant,
    project_settings_open:bool,project_draft:Option<ProjectSettingsDraft>,export_job:Option<ExportJob>,
}
impl Default for App{
    fn default()->Self{Self{p:Project::default(),path:None,layer:0,time:0,selected:BTreeSet::new(),undo:vec![],redo:vec![],dirty:false,mode:Mode::Animate,tool:Tool::Pen,color:Color32::from_rgb(31,33,40),accent:Color32::from_rgb(255,205,67),width:7.,opacity:1.,zoom:1.,pan:Vec2::ZERO,draft:None,erase_before:None,play:false,last_tick:Instant::now(),onion:false,settings:false,status:"Ready to create".into(),drag:None,drag_shift:0,cell_width:29.,timeline_height:222.,layer_width:240.,pending_new:false,pending_close:false,allow_close:false,drag_distance:0.,last_theme:None,smoothing:0.35,radius:9,ui_scale:1.,light:false,stroke_end:None,recovery_file:recovery::default_path(),recovery:None,pending_recovery:false,autosave_last:Instant::now(),project_settings_open:false,project_draft:None,export_job:None}}
}
#[derive(serde::Serialize,serde::Deserialize)]
struct Preferences { accent:[u8;3], cell_width:f32, zoom:f32, #[serde(default="default_smoothing")] smoothing:f32, #[serde(default="default_radius")] radius:u8, #[serde(default="default_scale")] ui_scale:f32, #[serde(default)] light:bool, #[serde(default="default_layer_width")] layer_width:f32, #[serde(default="default_timeline_height")] timeline_height:f32 }
fn default_smoothing()->f32{0.35}
fn default_radius()->u8{9}
fn default_scale()->f32{1.}
fn default_layer_width()->f32{240.}
fn default_timeline_height()->f32{222.}
impl App{
    fn from_context(cc:&eframe::CreationContext<'_>)->Self{
        let mut app=Self::default();
        if let Some(p)=cc.storage.and_then(|s|eframe::get_value::<Preferences>(s,"stick.preferences.v1")){
            app.accent=Color32::from_rgb(p.accent[0],p.accent[1],p.accent[2]);
            if p.cell_width.is_finite(){app.cell_width=p.cell_width.clamp(16.,42.);}
            if p.zoom.is_finite(){app.zoom=p.zoom.clamp(0.25,3.);}
            if p.smoothing.is_finite(){app.smoothing=p.smoothing.clamp(0.,0.9);}
            app.radius=p.radius.min(18);app.light=p.light;
            if p.ui_scale.is_finite(){app.ui_scale=p.ui_scale.clamp(0.8,1.4);}
            if p.layer_width.is_finite(){app.layer_width=p.layer_width.clamp(180.,500.);}
            if p.timeline_height.is_finite(){app.timeline_height=p.timeline_height.clamp(110.,500.);}
        }
        if let Some(path)=app.recovery_file.clone(){
            match recovery::load(&path){
                Ok(Some(snapshot))=>{app.recovery=Some(snapshot);app.pending_recovery=true;app.status="An unsaved recovery session was found".into();}
                Ok(None)=>{},
                Err(e)=>app.status=format!("Recovery file could not be read: {e}"),
            }
        }
        app
    }
    fn snapshot(&mut self,old:Project){
        if let Some(entry)=HistoryEntry::between(old,&self.p){
            const MAX_HISTORY_BYTES:usize=96*1024*1024;
            const MAX_HISTORY_ENTRIES:usize=40;
            if entry.estimated_bytes()>MAX_HISTORY_BYTES{
                self.undo.clear();self.redo.clear();
                self.status="Undo history reset: this edit was too large to retain safely".into();
            }else{
                self.undo.push(entry);
                while self.undo.len()>MAX_HISTORY_ENTRIES||
                    self.undo.iter().map(HistoryEntry::estimated_bytes).sum::<usize>()>MAX_HISTORY_BYTES{
                    if self.undo.len()<=1{break}
                    self.undo.remove(0);
                }
                self.redo.clear();
            }
            self.dirty=true;
        }
    }
    fn clear_recovery(&mut self){recovery::remove(self.recovery_file.as_deref());self.recovery=None;}
    fn autosave(&mut self){
        if !self.dirty||self.pending_recovery||self.autosave_last.elapsed()<Duration::from_secs(20){return}
        if let Some(path)=self.recovery_file.clone(){
            let original=self.path.as_ref().map(|p|p.to_string_lossy().into_owned());
            match recovery::save(&path,&self.p,original){
                Ok(())=>self.status="Automatic recovery snapshot saved".into(),
                Err(e)=>self.status=format!("Automatic recovery failed: {e}"),
            }
        }
        self.autosave_last=Instant::now();
    }
    fn normalize(&mut self){
        self.layer=self.layer.min(self.p.layers.len()-1);self.time=self.time.min(self.p.length-1);
        self.selected.retain(|&(l,t)|self.p.layers.get(l).is_some_and(|x|x.keys.contains_key(&t)));
    }
    fn undo(&mut self){if let Some(entry)=self.undo.pop(){entry.apply_before(&mut self.p);self.redo.push(entry);self.normalize();self.dirty=true;}}
    fn redo(&mut self){if let Some(entry)=self.redo.pop(){entry.apply_after(&mut self.p);self.undo.push(entry);self.normalize();self.dirty=true;}}
    fn save(&mut self){
        let Some(path)=self.path.clone().or_else(||rfd::FileDialog::new().add_filter("Stick project",&["stick"]).set_file_name("Untitled.stick").save_file()) else{return};
        match self.p.save(&path){Ok(())=>{self.path=Some(path);self.dirty=false;self.clear_recovery();self.status="Project saved".into()},Err(e)=>self.status=e}
    }
    fn open(&mut self){
        if self.dirty{self.status="Save the current project before opening another.".into();return}
        if let Some(path)=rfd::FileDialog::new().add_filter("Stick project",&["stick"]).pick_file(){
            match Project::load(&path){Ok(p)=>{self.p=p;self.path=Some(path);self.layer=0;self.time=0;self.selected.clear();self.undo.clear();self.redo.clear();self.play=false;self.dirty=false;self.clear_recovery();self.status="Project opened".into()},Err(e)=>self.status=e}
        }
    }
    fn new_project(&mut self){
        self.clear_recovery();
        self.p=Project::default();self.path=None;self.undo.clear();self.redo.clear();self.selected.clear();self.layer=0;self.time=0;self.play=false;self.dirty=false;self.draft=None;self.erase_before=None;self.pan=Vec2::ZERO;self.status="New project".into();
    }
    fn export(&mut self){
        if let Some(path)=rfd::FileDialog::new().add_filter("PNG image",&["png"]).set_file_name("frame.png").save_file(){
            self.status=match render::render(&self.p,self.time){
                Some(p)=>match p.save_png(path){Ok(())=>"PNG exported (transparent background)".into(),Err(e)=>e.to_string()},
                None=>"Unable to allocate image".into()
            }
        }
    }
    fn export_sequence(&mut self){
        if self.export_job.is_some(){return}
        let Some(parent)=rfd::FileDialog::new().pick_folder() else{return};
        let project=self.p.clone();let total=project.length;let (tx,rx)=mpsc::channel();
        let cancel=Arc::new(AtomicBool::new(false));let worker_cancel=cancel.clone();
        let worker=std::thread::Builder::new().name("stick-png-export".into()).spawn(move||{
            let result=export::export_png_sequence(&project,&parent,&worker_cancel,|n|tx.send(ExportMessage::Progress(n)).is_ok());
            let _=tx.send(ExportMessage::Finished(result));
        });
        match worker{
            Ok(_)=>{self.export_job=Some(ExportJob{receiver:rx,completed:0,total,cancel});self.status="Exporting PNG frame sequence in the background".into();}
            Err(e)=>self.status=format!("Could not start export worker: {e}"),
        }
    }
    fn poll_export(&mut self,ctx:&egui::Context){
        let mut finished=None;
        if let Some(job)=self.export_job.as_mut(){
            loop{match job.receiver.try_recv(){
                Ok(ExportMessage::Progress(n))=>job.completed=n,
                Ok(ExportMessage::Finished(result))=>{finished=Some(result);break},
                Err(TryRecvError::Empty)=>break,
                Err(TryRecvError::Disconnected)=>{finished=Some(Err("PNG export worker stopped unexpectedly".into()));break},
            }}
        }
        if let Some(result)=finished{
            self.export_job=None;
            self.status=match result{Ok(path)=>format!("PNG sequence exported to {}",path.display()),Err(e) if e=="Export cancelled"=>"PNG sequence export cancelled".into(),Err(e)=>format!("PNG sequence export failed: {e}")};
        }
        if self.export_job.is_some(){ctx.request_repaint_after(Duration::from_millis(100));}
    }
    fn project_settings_window(&mut self,ctx:&egui::Context){
        if !self.project_settings_open{return}
        let min_len=self.p.layers.iter().flat_map(|l|l.keys.keys()).max().map(|t|t+1).unwrap_or(1);
        let mut visible=self.project_settings_open;let mut action=0;
        if let Some(draft)=self.project_draft.as_mut(){
            egui::Window::new("Project settings").collapsible(false).open(&mut visible).show(ctx,|ui|{
                ui.label("Project name");ui.text_edit_singleline(&mut draft.name);
                ui.horizontal(|ui|{ui.add(egui::DragValue::new(&mut draft.width).range(16..=4096).prefix("Width "));ui.add(egui::DragValue::new(&mut draft.height).range(16..=4096).prefix("Height "));});
                ui.horizontal(|ui|{ui.add(egui::DragValue::new(&mut draft.fps).range(1..=60).suffix(" fps"));ui.add(egui::DragValue::new(&mut draft.length).range(min_len..=MAX_FRAMES).prefix("Frames "));});
                ui.separator();ui.small("Changing canvas dimensions keeps existing artwork at its current document coordinates; it does not scale the artwork.");
                ui.horizontal(|ui|{if ui.button("Apply settings").clicked(){action=1;}if ui.button("Cancel").clicked(){action=2;}});
            });
        }
        if action!=0{visible=false;}
        self.project_settings_open=visible;
        if action==1{
            if let Some(draft)=self.project_draft.take(){
                let old=self.p.clone();self.p.name=draft.name.trim().to_owned();self.p.width=draft.width;self.p.height=draft.height;self.p.fps=draft.fps;self.p.length=draft.length;
                if self.p.valid(){self.normalize();self.snapshot(old);self.status="Project settings updated".into();}
                else{self.p=old;self.status="Invalid project settings; changes were not applied".into();}
            }
        }else if action==2||!visible{self.project_draft=None;}
    }
    fn delete_keys(&mut self){
        let cells=if self.selected.is_empty(){BTreeSet::from([(self.layer,self.time)])}else{self.selected.clone()};
        let old=self.p.clone();if self.p.delete(&cells){self.snapshot(old);self.selected.clear();self.status="Keyframes deleted".into();}
    }
    fn add_key(&mut self,duplicate:bool){
        if self.p.layers[self.layer].locked{self.status="Layer is locked".into();return}
        let old=self.p.clone();
        let l=&mut self.p.layers[self.layer];
        if l.keys.contains_key(&self.time){self.status="Keyframe already exists".into();return}
        let f=if duplicate{l.exposed(self.time).cloned().unwrap_or_default()}else{Frame::default()};
        l.keys.insert(self.time,f);self.snapshot(old);self.selected=BTreeSet::from([(self.layer,self.time)]);
    }
    fn select(&mut self,c:Cell,multi:bool){
        self.layer=c.0;self.time=c.1;self.play=false;
        if multi{
            if self.p.layers[c.0].keys.contains_key(&c.1)&&!self.selected.insert(c){self.selected.remove(&c);}
        }else{self.selected.clear();if self.p.layers[c.0].keys.contains_key(&c.1){self.selected.insert(c);}}
    }
    fn move_keys(&mut self,delta:i32){
        let old=self.p.clone();match self.p.relocate(&self.selected,delta){
            Ok(next)=>{self.selected=next;if let Some(&(l,t))=self.selected.iter().next(){self.layer=l;self.time=t;}self.snapshot(old);self.status="Keyframes moved".into()},
            Err(e)=>self.status=e.into()
        }
    }
    fn theme(&mut self,ctx:&egui::Context){
        let key=(self.accent,self.radius,self.ui_scale.to_bits(),self.light);
        if self.last_theme==Some(key){return}
        self.last_theme=Some(key);
        design::apply(ctx,self.accent,self.radius,self.ui_scale,self.light);
    }
    fn top(&mut self,ctx:&egui::Context){
        egui::TopBottomPanel::top("header").show(ctx,|ui|{
            ui.horizontal(|ui|{
                ui.heading(RichText::new("STICK").color(self.accent).strong().size(24.));
                ui.label(RichText::new("PRO").color(self.accent).strong());
                ui.separator();
                if ui.button("New").clicked(){if self.dirty{self.pending_new=true}else{self.new_project()}}
                if ui.button("Open").clicked(){self.open()}
                if ui.button("Save").clicked(){self.save()}
                if ui.add_enabled(!self.undo.is_empty(),egui::Button::new("Undo")).clicked(){self.undo()}
                if ui.add_enabled(!self.redo.is_empty(),egui::Button::new("Redo")).clicked(){self.redo()}
                ui.separator();
                ui.label(format!("{}{}",self.p.name,if self.dirty{" *"}else{""}));
                ui.with_layout(egui::Layout::right_to_left(egui::Align::Center),|ui|{
                    if ui.button(RichText::new("Export PNG").color(self.accent)).clicked(){self.export()}
                    if ui.add_enabled(self.export_job.is_none(),egui::Button::new("Export frames")).clicked(){self.export_sequence()}
                    if ui.button("Project settings").clicked(){self.project_draft=Some(ProjectSettingsDraft::from(&self.p));self.project_settings_open=true;}
                    if ui.button("Customize").clicked(){self.settings=!self.settings;}
                    ui.selectable_value(&mut self.mode,Mode::Animate,"Animate");
                    ui.selectable_value(&mut self.mode,Mode::Draw,"Draw");
                });
            });
        });
        egui::TopBottomPanel::top("properties").show(ctx,|ui|{
            ui.horizontal(|ui|{
                ui.label(RichText::new(format!("{:?}",self.tool)).color(self.accent).strong());
                ui.add(egui::Slider::new(&mut self.width,1.0..=128.).text("Size"));
                ui.add(egui::Slider::new(&mut self.opacity,0.05..=1.).text("Opacity"));
                ui.add(egui::Slider::new(&mut self.smoothing,0.0..=0.9).text("Smooth").custom_formatter(|v,_|format!("{:.0}%",v*100.)));
                ui.color_edit_button_srgba(&mut self.color);
                ui.separator();
                ui.add(egui::Slider::new(&mut self.zoom,0.25..=3.).text("Zoom"));
                if ui.button("Fit").clicked(){self.zoom=1.;self.pan=Vec2::ZERO;}
            });
        });
    }
    fn tools(&mut self,ctx:&egui::Context){
        egui::SidePanel::left("tools").resizable(false).exact_width(62.).show(ctx,|ui|{
            ui.vertical_centered(|ui|{
                ui.add_space(8.);
                for (tool,label) in TOOLS{
                    let (r,res)=ui.allocate_exact_size(Vec2::splat(44.),Sense::click());
                    let active=self.tool==tool;
                    let hover=ctx.animate_bool(res.id,res.hovered()||active);
                    let fill=if active{self.accent.gamma_multiply(0.25)}else{Color32::from_rgb((31.+23.*hover) as u8,(34.+25.*hover) as u8,(42.+28.*hover) as u8)};
                    ui.painter().rect_filled(r,self.radius,fill);
                    if active{ui.painter().rect_stroke(r,self.radius,Stroke::new(1.5,self.accent),StrokeKind::Inside);}
                    icon(ui.painter(),r,tool,if active{self.accent}else{Color32::from_rgb(215,219,228)});
                    if res.on_hover_text(label).clicked(){self.tool=tool;}
                    ui.add_space(3.);
                }
                ui.separator();ui.color_edit_button_srgba(&mut self.color);
            });
        });
    }
    fn layers(&mut self,ctx:&egui::Context){
        let panel=egui::SidePanel::right("layers").default_width(self.layer_width).min_width(180.).show(ctx,|ui|{
            ui.horizontal(|ui|{
                ui.heading("Layers");
                if ui.button("+").clicked()&&self.p.layers.len()<MAX_LAYERS{
                    let old=self.p.clone();self.p.layers.insert(0,Layer::new(format!("Layer {}",self.p.layers.len()+1)));self.layer=0;self.selected.clear();self.snapshot(old);
                }
                if ui.button("−").on_hover_text("Delete active layer").clicked()&&self.p.layers.len()>1{
                    let old=self.p.clone();self.p.layers.remove(self.layer);self.selected.clear();self.normalize();self.snapshot(old);
                }
            });
            ui.separator();
            egui::ScrollArea::vertical().id_salt("layers-scroll").max_height(420.).show(ui,|ui|{
                for i in 0..self.p.layers.len(){
                    let mut visibility=false;let mut locking=false;
                    ui.push_id(i,|ui|{
                        ui.horizontal(|ui|{
                            let l=&self.p.layers[i];
                            if ui.small_button(if l.visible{"●"}else{"○"}).on_hover_text("Visibility").clicked(){visibility=true;}
                            if ui.small_button(if l.locked{"L"}else{"U"}).on_hover_text("Lock / unlock painting").clicked(){locking=true;}
                            let count=l.keys.len();
                            if ui.selectable_label(self.layer==i,&l.name).on_hover_text(format!("{count} keyframes")).clicked(){self.layer=i;self.selected.clear();}
                        });
                    });
                    if visibility||locking{let old=self.p.clone();if visibility{self.p.layers[i].visible=!self.p.layers[i].visible;}if locking{self.p.layers[i].locked=!self.p.layers[i].locked;}self.snapshot(old);}
                }
            });
            ui.separator();
            let old=self.p.clone();let l=&mut self.p.layers[self.layer];
            ui.label("Active layer");
            let a=ui.text_edit_singleline(&mut l.name);
            let b=ui.add(egui::Slider::new(&mut l.opacity,0.0..=1.).text("Opacity"));
            if a.changed()||b.changed(){self.snapshot(old);}
            ui.add_space(12.);ui.heading("Palette");
            ui.horizontal_wrapped(|ui|for rgb in [[30,32,39],[255,205,67],[253,140,98],[248,153,170],[94,204,168],[109,174,245],[163,132,235],[255,255,255]]{
                let c=Color32::from_rgb(rgb[0],rgb[1],rgb[2]);
                if ui.add(egui::Button::new(" ").fill(c).min_size(Vec2::splat(24.))).clicked(){self.color=c;}
            });
            ui.separator();ui.label(RichText::new("STICK / Studio").color(self.accent));
            ui.small("Independent drawing engine • Remake");
        });
        self.layer_width=panel.response.rect.width().clamp(180.,500.);
    }
    fn timeline(&mut self,ctx:&egui::Context){
        if self.mode==Mode::Draw{return}
        let panel=egui::TopBottomPanel::bottom("timeline").resizable(true).default_height(self.timeline_height).min_height(110.).show(ctx,|ui|{
            ui.horizontal_wrapped(|ui|{
                ui.heading(RichText::new("Timeline").color(self.accent));
                if ui.button(if self.play{"Pause"}else{"Play"}).clicked(){self.play=!self.play;self.last_tick=Instant::now();}
                if ui.button("|<").clicked(){self.time=0;self.play=false;}
                if ui.button("<").clicked(){self.time=self.time.saturating_sub(1);self.play=false;}
                if ui.button(">").clicked(){self.time=(self.time+1).min(self.p.length-1);self.play=false;}
                ui.label(format!("{} / {}",self.time+1,self.p.length));
                if ui.button("+ Key").clicked(){self.add_key(false)}
                if ui.button("Copy hold").clicked(){self.add_key(true)}
                if ui.button("Delete").clicked(){self.delete_keys()}
                if ui.button("Clear selection").clicked(){self.selected.clear();}
                ui.checkbox(&mut self.onion,"Onion");
                let old=self.p.clone();
                let fps=ui.add(egui::DragValue::new(&mut self.p.fps).range(1..=60).suffix(" fps"));
                let min_len=self.p.layers.iter().filter_map(|l|l.keys.keys().next_back().map(|n|n+1)).max().unwrap_or(1);
                let len=ui.add(egui::DragValue::new(&mut self.p.length).range(min_len..=MAX_FRAMES).prefix("Length "));
                if fps.changed()||len.changed(){self.normalize();self.snapshot(old);}
                ui.add(egui::Slider::new(&mut self.cell_width,16.0..=42.).text("Cells"));
            });
            ui.separator();
            let cw=self.cell_width;let rows=self.p.layers.len();let cols=self.p.length;
            let mut action=None;
            let mut move_delta=0;
            egui::ScrollArea::both().id_salt("timeline-scroll").auto_shrink([false,false]).show_viewport(ui,|ui,viewport|{
                let (rect,_)=ui.allocate_exact_size(Vec2::new(118.+cw*cols as f32,24.+29.*rows as f32),Sense::hover());
                let clip=ui.clip_rect();
                let first=(((viewport.min.x-118.)/cw).floor().max(0.) as u32).min(cols);
                let end=(((viewport.max.x-118.)/cw).ceil().max(0.) as u32+1).min(cols);
                let y0=rect.top()+24.;
                let p=ui.painter().with_clip_rect(clip);
                for t in first..end{
                    let x=rect.left()+118.+t as f32*cw;
                    let r=Rect::from_min_size(Pos2::new(x,rect.top()),Vec2::new(cw-1.,22.));
                    let hit=ui.interact(r,ui.id().with(("ruler",t)),Sense::click());
                    if hit.clicked(){action=Some((0,self.layer,t,false));}
                    if t==self.time{p.rect_filled(r,5.,self.accent);}
                    p.text(r.center(),egui::Align2::CENTER_CENTER,(t+1).to_string(),egui::FontId::proportional(11.),if t==self.time{BG}else{Color32::LIGHT_GRAY});
                }
                for l in 0..rows{
                    let yy=y0+l as f32*29.;
                    if yy+29.<clip.top()||yy>clip.bottom(){continue}
                    let label=Rect::from_min_size(Pos2::new(rect.left(),yy),Vec2::new(116.,27.));
                    p.rect_filled(label,6.,if l==self.layer{self.accent.gamma_multiply(0.24)}else{BG});
                    p.text(label.left_center()+Vec2::new(8.,0.),egui::Align2::LEFT_CENTER,self.p.layers[l].name.chars().take(15).collect::<String>(),egui::FontId::proportional(12.),Color32::WHITE);
                    if ui.interact(label,ui.id().with(("layer",l)),Sense::click()).clicked(){action=Some((0,l,self.time,false));}
                    for t in first..end{
                        let cell=(l,t);let x=rect.left()+118.+t as f32*cw;
                        let r=Rect::from_min_size(Pos2::new(x,yy),Vec2::new(cw-2.,26.));
                        let key=self.p.layers[l].keys.get(&t);
                        let held=self.p.layers[l].exposed(t).is_some();
                        let selected=self.selected.contains(&cell);
                        let res=ui.interact(r,ui.id().with(("cell",l,t)),Sense::click_and_drag());
                        let fill=if key.is_some_and(|f|!f.marks.is_empty()){self.accent.gamma_multiply(if l%2==0{0.83}else{0.57})}else if key.is_some(){Color32::from_rgb(104,101,80)}else if held{Color32::from_rgb(63,61,48)}else{BG};
                        p.rect_filled(r,5.,fill);
                        if key.is_some(){p.circle_filled(r.center(),3.,if key.is_some_and(|f|!f.marks.is_empty()){BG}else{self.accent});}
                        if selected{p.rect_stroke(r,5.,Stroke::new(2.,GREEN),StrokeKind::Inside);}
                        if t==self.time{p.line_segment([r.left_top(),r.left_bottom()],Stroke::new(1.5,self.accent));}
                        if res.clicked(){action=Some((0,l,t,ctx.input(|i|i.modifiers.ctrl||i.modifiers.command)));}
                        if res.drag_started()&&key.is_some(){if !selected{self.selected=BTreeSet::from([cell]);}self.drag=Some(cell);self.drag_shift=0;self.drag_distance=0.;}
                        if self.drag==Some(cell)&&res.dragged(){self.drag_distance=res.drag_delta().x;self.drag_shift=(self.drag_distance/cw).round() as i32;}
                        if self.drag==Some(cell)&&res.drag_stopped(){move_delta=self.drag_shift;self.drag=None;self.drag_shift=0;action=Some((3,l,t,false));}
                        res.context_menu(|ui|{
                            if ui.button("Delete selected keyframes").clicked(){if !selected{self.selected=BTreeSet::from([cell]);}action=Some((1,l,t,false));ui.close_menu();}
                            if ui.button("Deselect all").clicked(){action=Some((2,l,t,false));ui.close_menu();}
                        });
                    }
                }
            });
            if let Some((kind,l,t,multi))=action{
                match kind{0=>self.select((l,t),multi),1=>self.delete_keys(),2=>self.selected.clear(),3=>self.move_keys(move_delta),_=>{}}
            }
            if let Some(origin)=self.drag{ui.small(format!("Moving frame {} by {:+} cells",origin.1+1,self.drag_shift));}
            ui.small("Ctrl + click: multi-select   •   Drag: move keys   •   Delete: remove keys");
        });
        self.timeline_height=panel.response.rect.height().clamp(110.,500.);
    }
    fn canvas(&mut self,ctx:&egui::Context){
        egui::CentralPanel::default().frame(egui::Frame::default().fill(if self.light{Color32::from_rgb(238,240,245)}else{BG})).show(ctx,|ui|{
            let avail=ui.available_size();let (r,res)=ui.allocate_exact_size(avail.max(Vec2::ZERO),Sense::click_and_drag());
            let fit=(r.width()/self.p.width as f32).min(r.height()/self.p.height as f32).max(0.001)*0.94*self.zoom;
            let canvas=Rect::from_center_size(r.center()+self.pan,Vec2::new(self.p.width as f32*fit,self.p.height as f32*fit));
            let painter=ui.painter().with_clip_rect(r.intersect(canvas));
            painter.rect_filled(canvas,0.,Color32::from_rgb(249,247,242));
            if self.onion&&self.time>0{for l in self.p.layers.iter().rev().filter(|l|l.visible){if let Some(f)=l.exposed(self.time-1){for m in &f.marks{paint_mark(&painter,canvas,fit,m,0.17*l.opacity);}}}}
            for l in self.p.layers.iter().rev().filter(|l|l.visible){if let Some(f)=l.exposed(self.time){for m in &f.marks{paint_mark(&painter,canvas,fit,m,l.opacity);}}}
            if let Some(m)=&self.draft{
                if self.tool==Tool::Ellipse&&m.points.len()>1{let mut visible=m.clone();visible.points.remove(0);paint_mark(&painter,canvas,fit,&visible,self.p.layers[self.layer].opacity);}
                else{paint_mark(&painter,canvas,fit,m,self.p.layers[self.layer].opacity);}
            }
            let pos=res.interact_pointer_pos().filter(|p|canvas.contains(*p)).map(|p|[(p.x-canvas.left())/fit,(p.y-canvas.top())/fit]);
            let editable=!self.p.layers[self.layer].locked&&self.p.layers[self.layer].visible&&!self.play;
            if self.tool==Tool::Hand&&res.dragged(){self.pan+=ctx.input(|i|i.pointer.delta());}
            else if editable{
                if res.drag_started(){
                    if let Some(pt)=pos{
                        self.stroke_end=Some(pt);
                        if self.tool==Tool::Eraser{self.erase_before=Some(self.p.clone());}
                        else{
                            let mut rgba=self.color.to_array();rgba[3]=(self.opacity*255.*if self.tool==Tool::Marker{0.42}else{1.}) as u8;
                            self.draft=Some(Mark{points:vec![pt],rgba,width:self.width});
                        }
                    }
                }
                if res.dragged(){if let Some(pt)=pos{
                    self.stroke_end=Some(pt);
                    if let Some(d)=self.draft.as_mut(){
                        match self.tool{
                            Tool::Line=>{d.points.truncate(1);d.points.push(pt);}
                            Tool::Rectangle=>{let a=d.points[0];d.points=vec![a,[pt[0],a[1]],pt,[a[0],pt[1]],a];}
                            Tool::Ellipse=>{let a=d.points[0];let mut pts=Vec::with_capacity(49);pts.push(a);for i in 0..=48{let t=i as f32*std::f32::consts::TAU/48.;pts.push([(a[0]+pt[0])/2.+(pt[0]-a[0])/2.*t.cos(),(a[1]+pt[1])/2.+(pt[1]-a[1])/2.*t.sin()]);}d.points=pts;}
                            _=>brush::push_point(d,pt,self.smoothing),
                        }
                    }
                    if self.erase_before.is_some(){
                        let layer=&mut self.p.layers[self.layer];
                        let hit=|m:&Mark|brush::hits(m,pt,self.width/2.);
                        if layer.exposed(self.time).is_some_and(|f|f.marks.iter().any(hit)){layer.editable_frame(self.time).marks.retain(|m|!hit(m));}
                    }
                }}
            }
            if editable && res.clicked() && self.tool!=Tool::Hand && self.draft.is_none() && self.erase_before.is_none(){
                if let Some(pt)=pos{
                    let old=self.p.clone();
                    if self.tool==Tool::Eraser{
                        let layer=&mut self.p.layers[self.layer];
                        if layer.exposed(self.time).is_some_and(|f|f.marks.iter().any(|m|brush::hits(m,pt,self.width/2.))){
                            layer.editable_frame(self.time).marks.retain(|m|!brush::hits(m,pt,self.width/2.));
                        }
                    }else{
                        let mut rgba=self.color.to_array();rgba[3]=(self.opacity*255.*if self.tool==Tool::Marker{0.42}else{1.}) as u8;
                        self.p.layers[self.layer].editable_frame(self.time).marks.push(Mark{points:vec![pt],rgba,width:self.width});
                    }
                    self.snapshot(old);
                }
            }
            if res.drag_stopped()||!ctx.input(|i|i.pointer.primary_down()){
                if let Some(mut mark)=self.draft.take(){
                    if matches!(self.tool,Tool::Pen|Tool::Marker){if let Some(pt)=self.stroke_end{brush::finish(&mut mark,pt);}}
                    if self.tool==Tool::Ellipse&&mark.points.len()>1{mark.points.remove(0);}
                    if editable{let old=self.p.clone();self.p.layers[self.layer].editable_frame(self.time).marks.push(mark);self.snapshot(old);}
                }
                if let Some(old)=self.erase_before.take(){self.snapshot(old);}
                self.stroke_end=None;
            }
        });
    }
}
fn paint_mark(p:&egui::Painter,canvas:Rect,scale:f32,m:&Mark,opacity:f32){
    let c=Color32::from_rgba_unmultiplied(m.rgba[0],m.rgba[1],m.rgba[2],(m.rgba[3] as f32*opacity) as u8);
    let pts:Vec<Pos2>=m.points.iter().map(|a|canvas.min+Vec2::new(a[0]*scale,a[1]*scale)).collect();
    if pts.len()==1{p.circle_filled(pts[0],m.width*scale/2.,c);}else if pts.len()>1{p.add(egui::Shape::line(pts,Stroke::new(m.width*scale,c)));}
}
fn icon(p:&egui::Painter,r:Rect,tool:Tool,c:Color32){
    let m=r.center();let pt=|x:f32,y:f32|m+Vec2::new(x,y);let s=Stroke::new(2.3,c);
    match tool{
        Tool::Pen|Tool::Marker=>{p.line_segment([pt(-10.,10.),pt(10.,-10.)],Stroke::new(if tool==Tool::Marker{6.}else{3.},c));p.line_segment([pt(6.,-10.),pt(10.,-6.)],s);p.circle_filled(pt(-11.,11.),1.5,c);}
        Tool::Eraser=>{p.add(egui::Shape::closed_line(vec![pt(-12.,3.),pt(3.,-12.),pt(12.,-3.),pt(-3.,12.)],s));p.line_segment([pt(-7.,-2.),pt(2.,7.)],s);}
        Tool::Line=>{p.line_segment([pt(-11.,11.),pt(11.,-11.)],s);p.circle_filled(pt(-11.,11.),2.,c);p.circle_filled(pt(11.,-11.),2.,c);}
        Tool::Rectangle=>{p.rect_stroke(Rect::from_center_size(m,Vec2::new(23.,18.)),4.,s,StrokeKind::Inside);}
        Tool::Ellipse=>{p.circle_stroke(m,11.,s);}
        Tool::Hand=>{p.line_segment([pt(-12.,0.),pt(12.,0.)],s);p.line_segment([pt(0.,-12.),pt(0.,12.)],s);for (x,y) in [(-1.,0.),(1.,0.),(0.,-1.),(0.,1.)]{let tip=pt(x*12.,y*12.);p.line_segment([tip,pt(x*6.-y*4.,y*6.+x*4.)],s);p.line_segment([tip,pt(x*6.+y*4.,y*6.-x*4.)],s);}}
    }
}
impl eframe::App for App{
    fn save(&mut self,storage:&mut dyn eframe::Storage){
        eframe::set_value(storage,"stick.preferences.v1",&Preferences{accent:[self.accent.r(),self.accent.g(),self.accent.b()],cell_width:self.cell_width,zoom:self.zoom,smoothing:self.smoothing,radius:self.radius,ui_scale:self.ui_scale,light:self.light,layer_width:self.layer_width,timeline_height:self.timeline_height});
    }
    fn update(&mut self,ctx:&egui::Context,_:&mut eframe::Frame){
        self.theme(ctx);
        if self.pending_recovery{
            let mut choice=0;
            egui::CentralPanel::default().show(ctx,|ui|{
                ui.vertical_centered(|ui|{
                    ui.add_space(110.);
                    ui.heading(RichText::new("Welcome back to Stick Pro").color(self.accent).size(27.));
                    ui.add_space(12.);
                    ui.label("An automatic recovery snapshot from your previous session was found.");
                    ui.label("Restore it to continue, or discard it and start fresh.");
                    ui.add_space(18.);
                    if ui.button(RichText::new("Restore recovered project").strong().color(self.accent)).clicked(){choice=1;}
                    if ui.button("Discard recovery").clicked(){choice=2;}
                });
            });
            if choice==1{
                if let Some(snapshot)=self.recovery.take(){
                    self.p=snapshot.project;self.path=snapshot.original_path.map(PathBuf::from);
                    self.layer=0;self.time=0;self.selected.clear();self.undo.clear();self.redo.clear();
                    self.play=false;self.dirty=true;self.normalize();self.status="Unsaved project recovered".into();
                    self.autosave_last=Instant::now();
                }
                self.pending_recovery=false;
            }else if choice==2{self.clear_recovery();self.pending_recovery=false;self.status="Recovery discarded".into();}
            return;
        }
        self.poll_export(ctx);
        if self.dirty{ctx.request_repaint_after(Duration::from_secs(2));}
        if self.play{
            let interval=Duration::from_secs_f64(1./self.p.fps as f64);let elapsed=self.last_tick.elapsed();
            if elapsed>=interval{let steps=(elapsed.as_secs_f64()/interval.as_secs_f64()).floor() as u32;self.time=(self.time+steps%self.p.length)%self.p.length;self.last_tick=Instant::now();}
            ctx.request_repaint_after(interval);
        }
        if !self.pending_new&&!self.pending_close&&!self.settings&&!self.project_settings_open&&ctx.input(|i|i.key_pressed(egui::Key::Escape)){
            let mut cancelled=false;
            if self.draft.take().is_some(){cancelled=true;}
            if let Some(old)=self.erase_before.take(){self.p=old;self.normalize();cancelled=true;}
            if self.drag.take().is_some(){self.drag_shift=0;cancelled=true;}
            if let Some(job)=&self.export_job{job.cancel.store(true,Ordering::Relaxed);cancelled=true;}
            if cancelled{self.stroke_end=None;self.status="Current operation cancelled".into();}
        }
        if !ctx.wants_keyboard_input()&&!self.pending_new&&!self.pending_close&&!self.settings&&!self.project_settings_open&&self.draft.is_none()&&self.erase_before.is_none(){
            if ctx.input(|i|i.key_pressed(egui::Key::Delete)){self.delete_keys();}
            if ctx.input(|i|i.key_pressed(egui::Key::B)){self.tool=Tool::Pen;}
            if ctx.input(|i|i.key_pressed(egui::Key::M)){self.tool=Tool::Marker;}
            if ctx.input(|i|i.key_pressed(egui::Key::E)){self.tool=Tool::Eraser;}
            if ctx.input(|i|i.key_pressed(egui::Key::L)){self.tool=Tool::Line;}
            if ctx.input(|i|i.key_pressed(egui::Key::R)){self.tool=Tool::Rectangle;}
            if ctx.input(|i|i.key_pressed(egui::Key::O)){self.tool=Tool::Ellipse;}
            if ctx.input(|i|i.key_pressed(egui::Key::H)){self.tool=Tool::Hand;}
            if ctx.input(|i|i.modifiers.command&&i.key_pressed(egui::Key::Z)){if ctx.input(|i|i.modifiers.shift){self.redo()}else{self.undo()}}
            if ctx.input(|i|i.modifiers.command&&i.key_pressed(egui::Key::S)){self.save()}
        }
        self.top(ctx);
        egui::TopBottomPanel::bottom("status").show(ctx,|ui|{ui.horizontal(|ui|{ui.small(&self.status);ui.separator();ui.small(format!("{} × {} • {} layers",self.p.width,self.p.height,self.p.layers.len()));if let Some(job)=&self.export_job{ui.separator();ui.add(egui::ProgressBar::new(job.completed as f32/job.total.max(1) as f32).desired_width(170.).text(format!("Exporting {}/{}",job.completed,job.total)));if ui.small_button("Cancel").clicked(){job.cancel.store(true,Ordering::Relaxed);}}});});
        self.timeline(ctx);self.tools(ctx);self.layers(ctx);self.canvas(ctx);
        if self.settings{let mut open=self.settings;egui::Window::new("Customize Studio").open(&mut open).show(ctx,|ui|{
            ui.label("Accent color");ui.color_edit_button_srgba(&mut self.accent);
            if ui.button("Classic yellow").clicked(){self.accent=Color32::from_rgb(255,205,67);}
            ui.add(egui::Slider::new(&mut self.cell_width,16.0..=42.).text("Timeline cells"));
            ui.add(egui::Slider::new(&mut self.radius,0..=18).text("Corner radius"));
            ui.add(egui::Slider::new(&mut self.ui_scale,0.8..=1.4).text("UI scale"));
            ui.checkbox(&mut self.light,"Light interface");
            if ui.button("Reset appearance").clicked(){self.accent=Color32::from_rgb(255,205,67);self.radius=9;self.ui_scale=1.;self.light=false;self.cell_width=29.;}
            ui.label("Drag the timeline and layer dividers to resize panels.");
        });self.settings=open;}
        self.project_settings_window(ctx);
        if self.pending_new{egui::Window::new("Unsaved project").collapsible(false).show(ctx,|ui|{
            ui.label("Create a new project and discard unsaved changes?");
            ui.horizontal(|ui|{if ui.button("Discard and create").clicked(){self.new_project();self.pending_new=false;}if ui.button("Cancel").clicked(){self.pending_new=false;}});
        });}
        if ctx.input(|i|i.viewport().close_requested())&&self.dirty&&!self.allow_close{
            ctx.send_viewport_cmd(egui::ViewportCommand::CancelClose);self.pending_close=true;
        }
        if self.pending_close{egui::Window::new("Close Stick Pro?").collapsible(false).show(ctx,|ui|{
            ui.label("The project has unsaved changes.");
            if ui.button("Save and close").clicked(){self.save();if !self.dirty{self.allow_close=true;ctx.send_viewport_cmd(egui::ViewportCommand::Close);}}
            if ui.button("Discard and close").clicked(){self.clear_recovery();self.allow_close=true;ctx.send_viewport_cmd(egui::ViewportCommand::Close);}
            if ui.button("Cancel").clicked(){self.pending_close=false;}
        });}
        self.autosave();
    }
}
fn main()->eframe::Result<()>{
    let options=eframe::NativeOptions{viewport:egui::ViewportBuilder::default().with_inner_size([1440.,900.]).with_min_inner_size([960.,640.]),..Default::default()};
    eframe::run_native("Stick Pro",options,Box::new(|cc|Ok(Box::new(App::from_context(cc)))))
}
