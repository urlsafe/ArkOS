"""Experimental SetYourArk! Windows desktop client."""
from queue import Empty
import sys
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

from transport import Connection

PROMPT='user$ark-os -'
BG, PANEL, LINE, WHITE, MUTED='#0a0a0b','#141416','#303034','#f4f4f5','#a5a5ad'
MONO=('Consolas',10)
HELP='''tree   status   manage   check   reboot
install <path.apa | path.adesk | path-app.bin>
set desktop|guard|wifi|bluetooth|speaker|mic|weather on|off
set init runrun|custom   set guard custom
route <module> <app-id | @native>
remove <app-id>   rollback <app-id | @desktop>
volume 0..100   beep   clear   help'''


class Window:
    def __init__(self,root,connection):
        self.root=root
        self.link=connection
        self.busy=self.online=False
        self.work=None
        self.items={}
        self.history=[]
        self.cursor=0
        root.title('SYA!   /   SetYourArk!')
        root.geometry('1020x660')
        root.minsize(875,560)
        root.configure(bg=BG)
        root.option_add('*Font',('Segoe UI',10))
        style=ttk.Style(root)
        style.theme_use('clam')
        style.configure('Treeview',background=PANEL,fieldbackground=PANEL,foreground=WHITE,
                        rowheight=28,borderwidth=0,font=('Segoe UI',10))
        style.map('Treeview',background=[('selected',WHITE)],foreground=[('selected',BG)])
        style.configure('TCombobox',fieldbackground=PANEL,background=PANEL,arrowcolor=WHITE,
                        foreground=WHITE,bordercolor=LINE,lightcolor=LINE,darkcolor=LINE,padding=6)
        style.map('TCombobox',fieldbackground=[('readonly',PANEL)],foreground=[('readonly',WHITE)])
        style.configure('Horizontal.TProgressbar',troughcolor=LINE,background=WHITE,borderwidth=0)
        root.option_add('*TCombobox*Listbox.background',PANEL)
        root.option_add('*TCombobox*Listbox.foreground',WHITE)
        def row(parent,bg=BG,**kw):
            f=tk.Frame(parent,bg=bg); f.pack(fill='x',**kw); return f
        def label(parent,text,fg=WHITE,font=MONO,**kw):
            l=tk.Label(parent,text=text,bg=parent['bg'],fg=fg,font=font)
            l.pack(side='left',**kw); return l
        def button(parent,text,fn,primary=False):
            b=tk.Button(parent,text=text,command=fn,bg=WHITE if primary else LINE,fg=BG if primary else WHITE,
                        relief='flat',bd=0,padx=12,pady=6,activebackground=MUTED,activeforeground=BG,cursor='hand2')
            b.pack(side='left',padx=(0,7)); return b
        top=row(root,padx=22,pady=(14,10))
        label(top,'SYA!',font=('Segoe UI',24,'bold'))
        label(top,'SetYourArk!  /  EXPERIMENTAL',MUTED,padx=14)
        self.port=ttk.Combobox(top,values=('Auto',),width=11,state='readonly',font=MONO)
        self.port.current(0); self.port.pack(side='right')
        self.port.bind('<<ComboboxSelected>>',self.choose_port)
        self.status=tk.Label(top,text='Searching USB…',bg=BG,fg=MUTED,font=MONO)
        self.status.pack(side='right',padx=15)
        actions=row(root,padx=22,pady=(4,14))
        button(actions,'Install package',self.pick,True)
        for text,cmd in [('Refresh','tree'),('Check files','check'),('Rollback','rollback'),('Remove','remove')]:
            button(actions,text,lambda c=cmd:self.action(c))
        button(actions,'Update OS',lambda:self.pick(True))
        button(actions,'Restart ArkOS',lambda:self.send('reboot'))
        self.progress=ttk.Progressbar(root,maximum=100)
        self.progress.pack(fill='x',padx=22)
        body=tk.Frame(root,bg=BG); body.pack(expand=True,fill='both',padx=22,pady=12)
        left=tk.Frame(body,bg=PANEL,width=385); left.pack(side='left',fill='y'); left.pack_propagate(False)
        right=tk.Frame(body,bg=PANEL); right.pack(side='left',fill='both',expand=True,padx=(12,0))
        label(row(left,PANEL,padx=12,pady=10),'01   /   DEVICE STRUCTURE',MUTED)
        bottom=row(left,PANEL,side='bottom',padx=10,pady=12)
        button(bottom,'Enable',lambda:self.action('on'))
        button(bottom,'Disable',lambda:self.action('off'))
        button(bottom,'Replace…',self.replace)
        self.tree=ttk.Treeview(left,show='tree',selectmode='browse',columns=('value',))
        self.tree.column('#0',width=135,minwidth=105); self.tree.column('value',width=220,minwidth=110)
        scroll=ttk.Scrollbar(left,orient='vertical',command=self.tree.yview)
        scroll.pack(side='right',fill='y'); self.tree.configure(yscrollcommand=scroll.set)
        self.tree.pack(fill='both',expand=True,padx=(6,0))
        self.tree.bind('<<TreeviewSelect>>',self.selected)
        head=row(right,PANEL,padx=12,pady=10)
        label(head,'02   /   ARKOS TERMINAL',MUTED)
        tk.Button(head,text='Help',command=lambda:self.send('help'),bg=PANEL,fg=WHITE,bd=0,cursor='hand2').pack(side='right')
        entry=row(right,LINE,side='bottom')
        label(entry,PROMPT,padx=(14,5),pady=14)
        self.entry=tk.Entry(entry,bg=LINE,fg=WHITE,insertbackground=WHITE,relief='flat',font=MONO)
        self.entry.pack(side='left',expand=True,fill='x',padx=(0,10))
        self.entry.bind('<Return>',self.submit)
        self.entry.bind('<Up>',lambda e:self.recall(-1)); self.entry.bind('<Down>',lambda e:self.recall(1))
        self.console=tk.Text(right,bg=PANEL,fg=WHITE,wrap='word',font=MONO,bd=0,padx=14,pady=8,spacing3=4,
                             state='disabled',width=20,height=12,selectbackground='#55555c')
        self.console.pack(fill='both',expand=True)
        self.note=label(row(root,padx=22,pady=(0,14)),'Early alpha · In development',MUTED)
        self.log('SetYourArk!  /  USB 115200\nConnect ArkOS using a data cable. For headless mode, press BOOT or A on the device.\n\nType help for commands.')
        self.entry.focus_set()
        root.protocol('WM_DELETE_WINDOW',self.close)
        root.after(60,self.events)

    def log(self,text):
        self.console.configure(state='normal')
        self.console.insert('end',text+'\n'); self.console.see('end'); self.console.configure(state='disabled')

    def draw(self,items):
        self.items=items
        previous=self.tree.focus()
        self.tree.delete(*self.tree.get_children())
        for path,value in items.items():
            if path.count('/')!=2 or not path.startswith('/'): continue
            parent,name=path.rsplit('/',1)
            if not self.tree.exists(parent): self.tree.insert('','end',parent,text=parent,open=True)
            self.tree.insert(parent,'end',path,text=name,values=(value,))
        if previous and self.tree.exists(previous):
            self.tree.focus(previous); self.tree.selection_set(previous)

    def selected(self,event):
        path=self.tree.focus()
        self.note.configure(text=path+'   '+self.items.get(path,''))

    def choose_port(self,event):
        if self.busy: self.port.set(self.link.preferred); return
        self.link.preferred=self.port.get()
        if self.online and self.link.preferred not in ('Auto',self.device_port):
            self.work=None; self.online=False
            self.status.configure(text='Switching USB…',fg=MUTED)
            self.draw({})

    def events(self):
        try:
            while True:
                kind,value=self.link.events.get_nowait()
                if kind=='log': self.log(value)
                elif kind=='ports': self.port.configure(values=['Auto',*value])
                elif kind=='tree': self.draw(value)
                elif kind=='progress': self.progress['value']=value
                elif kind=='done': self.busy=False; self.progress['value']=0
                elif kind=='device':
                    self.device_port,version,self.work=value or (None,None,None)
                    value=f'{self.device_port}  /  ArkOS {version}' if self.device_port else None
                    self.online=bool(value); self.busy=False; self.progress['value']=0
                    self.status.configure(text=value or 'Searching USB…',fg=WHITE if value else MUTED)
                    self.log('Connected: '+value if value else 'Disconnected. Searching USB…')
                    if not value: self.draw({})
        except Empty:
            self.root.after(60,self.events)

    def recall(self,step):
        self.cursor=max(0,min(len(self.history),self.cursor+step))
        self.entry.delete(0,'end')
        if self.cursor<len(self.history): self.entry.insert(0,self.history[self.cursor])
        return 'break'

    def submit(self,event):
        text=self.entry.get().strip(); self.entry.delete(0,'end')
        if text:
            self.history.append(text); self.cursor=len(self.history); self.send(text)

    def action(self,cmd):
        path=self.tree.focus(); name=path.split('/')[-1]
        if cmd in ('tree','check'): self.send(cmd); return
        if cmd in ('remove','rollback'):
            if path.startswith('/arkapps/'): name=self.items[path].split(' | ')[0]
            elif path=='/arkdesk/active' and cmd=='rollback': name='@desktop'
            else: self.log('Select an installed app or the active desktop for rollback.'); return
            self.send(cmd+' '+name); return
        if path.startswith('/modules/') or path in ('/system/guard','/system/desktop'):
            self.send(f'set {name} {cmd}')
        else: self.log('Select a module, guard or desktop in the device tree.')

    def replace(self):
        work=self.work
        path=self.tree.focus()
        if path in ('/system/desktop','/arkdesk/active'): self.pick(); return
        if path in ('/system/init','/system/guard'):
            key=path.split('/')[-1]
            options=['runrun' if key=='init' else 'on','custom']; prefix='set '+key
        elif path.startswith('/modules/'):
            options=['@native']+[v.split(' | ')[0] for k,v in self.items.items() if k.startswith('/arkapps/')]
            prefix='route '+path.split('/')[-1]
        else: self.log('Select a module, init, guard or desktop.'); return
        dialog=tk.Toplevel(self.root,bg=PANEL); dialog.title('Replace function'); dialog.transient(self.root)
        tk.Label(dialog,text=prefix,bg=PANEL,fg=WHITE,font=MONO).pack(pady=12)
        choice=ttk.Combobox(dialog,values=options,state='readonly',width=32); choice.current(0); choice.pack(padx=24)
        def apply():
            value=choice.get(); dialog.destroy()
            if self.same_device(work): self.send(prefix+' '+value)
        tk.Button(dialog,text='Apply',command=apply).pack(pady=14); dialog.grab_set()

    def pick(self,firmware=False):
        work=self.work
        if not self.online: self.log('Waiting for an ArkOS device.'); return
        filters=[('ArkOS firmware','*-app.bin')] if firmware else [('ArkOS packages','*.apa *.adesk')]
        path=filedialog.askopenfilename(filetypes=filters)
        if path and self.same_device(work): self.send('install '+path)

    def same_device(self,work):
        if self.online and work is self.work: return True
        self.log('USB connection changed. Select the device and try again.')
        return False

    def send(self,text):
        if text=='clear':
            self.console.configure(state='normal'); self.console.delete('1.0','end'); self.console.configure(state='disabled'); return
        self.log(f'{PROMPT} {text}')
        if text=='help': self.log(HELP); return
        if not self.online: self.log('Waiting for an ArkOS device.'); return
        if self.busy: self.log('Wait for the current operation.'); return
        # Keep the selection bound to this connection across modal dialogs.
        work=self.work
        command,_,arg=text.partition(' ')
        if command not in ('tree','status','manage','check','reboot','install','set','route','remove','rollback','volume','beep'):
            self.log('Unknown command. Type help.'); return
        if command not in ('tree','status'):
            warning='This pauses the desktop until you restart ArkOS.' if self.items.get('/system/mode')=='desktop' else ''
            if command=='reboot': warning='Restart the connected board?'
            if command=='install':
                arg=arg.strip('"')
                warning+='\nInstall only trusted files. Keep USB connected until the transfer finishes.'
            if command in ('remove','rollback','set','route'): warning+='\nChange the saved device configuration?'
            if warning and not messagebox.askokcancel('SetYourArk!',text+'\n\n'+warning): return
        if not self.same_device(work): return
        self.busy=True
        work.put(('upload',arg) if command=='install' else ('command',text))

    def close(self):
        if self.busy and not messagebox.askyesno('SetYourArk!','Interrupt the current operation?'): return
        self.link.stop.set(); self.root.destroy()


if __name__=='__main__':
    root=tk.Tk(); link=Connection(); window=Window(root,link)
    if '--self-test' in sys.argv:
        root.withdraw(); window.draw({'/system/version':'test','/modules/wifi':'on'})
        window.send('help'); root.update(); assert window.tree.exists('/modules/wifi')
        root.destroy()
    else:
        link.start(); root.mainloop()
