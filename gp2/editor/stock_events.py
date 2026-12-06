"""Edit individual typed operands and English text while preserving each kit's event graph."""
from dataclasses import dataclass
from functools import lru_cache
import struct
import opcodes

from media import u16,u32
from mission import ACTIONS,TESTS,SEQUEL_ONLY,Buffer,signature,operand_labels,check_operands,objective_label
from operands import layout,numeric,special_entities


@dataclass(frozen=True)
class Row:
    key: str
    label: str
    signature: str
    value: tuple
    address: int
    source: str
    command: str = ""
    code: int = -1


def string(data,at):
    end=data.find(b"\0",at)
    if end<at:raise ValueError("Unterminated mission text")
    return data[at:end].decode("latin1")


@lru_cache(maxsize=8)
def records(k):
    data=k.script
    events=[u32(data,u32(data,16)+i*4) for i in range(u16(data,4))]
    messages=[u32(data,u32(data,12)+i*4) for i in range(u16(data,2))]
    tables={"e":{n:("player" if i==k.player else f"obj{i}") for i,n in enumerate(k.records)},
            "t":{n:f"event{i}" for i,n in enumerate(events)},
            "m":{n:f"message{i}" for i,n in enumerate(messages)}}
    tables["T"]={0:"-", **tables["t"]}
    # A null scene pointer and PAL's two variable references occur in stock MOBs.
    tables["e"][0]="@null"
    tables["e"].update({off:key for key,off in special_entities(k).items() if off<0})
    tables["E"]={**tables["e"],0:"-"}
    def operation(key,title,op,at,library):
        found=next(((name,s) for name,(code,s) in library.items() if code==op and
                    (k.game=="gp2" or name not in SEQUEL_ONLY)),None)
        names=opcodes.names(k.game, library is TESTS)
        name=names[op] if 0 <= op < len(names) else f"native {op}"
        label=f"{title} · {name} [{op}]"
        if found is None:return Row(key,label,"" if library is TESTS and op==0 else "?",(),at,"script",code=op)
        alias,spec=found
        spec=signature(k.game,library is TESTS,op,spec)
        raw=layout(spec).unpack_from(data,at) if spec else ()
        values=[]
        for c,v in zip(spec,raw):
            if c in tables:
                if v not in tables[c]:return Row(key,label+" (unresolved reference)","?",raw,at,"script",code=op)
                values.append(tables[c][v])
            else:values.append(v+1 if c=="o" else v)
        return Row(key,label,spec,tuple(values),at,"script",alias,op)
    rows={}
    for i,ev in enumerate(events):
        test=operation(f"event{i}/when",f"Event {i}  when",data[ev+2],u32(data,ev+4),TESTS)
        rows[test.key]=test
        for j in range(data[ev+3]):
            at=u32(data,u32(data,ev+8)+4*j)
            action=operation(f"event{i}/do{j}",f"   {i}.{j}  do",u32(data,at),at+4,ACTIONS)
            rows[action.key]=action
    mot=k.get(k.objective_id)
    for i in range(32):
        addr=u32(mot,0)+i*4;key=f"objective{i+1}"
        rows[key]=Row(key,f"Objective {i+1}","text",(string(mot,u32(mot,addr)),),addr,"objective")
    for i,m in enumerate(messages):
        key=f"message{i}";rows[key]=Row(key,f"Radio {i}","text",(string(data,u32(data,m+4)),),m+4,"script")
    names={typ:{name:ptr for ptr,name in tab.items()} for typ,tab in tables.items()}
    return rows,names


def encode(k,row,values,names):
    if not isinstance(values,list):raise ValueError("Expected a list of typed values")
    if row.signature=="text":
        if len(values)!=1 or not isinstance(values[0],str):raise ValueError("Use a single text value")
        s=values[0]
        if any(ord(c)<32 for c in s) or len(s.encode("latin1"))>240:raise ValueError("Use up to 240 printable Latin-1 characters")
        if row.source=="objective":s=objective_label(k.game,s)
        return s.encode("latin1")+b"\0"
    if row.signature=="?" or len(values)!=len(row.signature):raise ValueError("This kit row has a fixed or unsupported operand layout")
    result=[]
    condition=row.key.endswith("/when")
    labels=operand_labels(condition,row.code,row.signature)
    for i,(c,v) in enumerate(zip(row.signature,values)):
        context=f"{row.label} operand {i+1} ({labels[i]})"
        if c in names:
            if not isinstance(v,str) or v not in names[c]:raise ValueError(f"{context} {v!r} must name an available reference")
            pointer=names[c][v]
            if v!=row.value[i] and c=="e":
                if pointer==0:raise ValueError(f"{context} requires an object reference")
                if i==0 and pointer>0:
                    kind=struct.unpack_from("<i",k.script,pointer+4)[0]
                    if condition and row.command=="nearest" and kind!=-1:
                        raise ValueError(f"{context} {v!r} must name a group")
                    if not condition and row.code in (41,42,49) and kind not in (-5,-3,-4):
                        raise ValueError(f"{context} {v!r} must name a team or runtime participant")
            result.append(pointer)
        else:
            # A neighboring edit must preserve unusual stock values verbatim.
            if type(v) is int and v==row.value[i]:
                result.append(v-1 if c=="o" else v)
            else:
                result.append(numeric(c,v,context,k.game))
    if tuple(values)==row.value:
        return layout(row.signature).pack(*result)
    check_operands(condition,row.code,values)
    # The original opcode fixes how native code interprets its integer operands.
    if row.command in ("inside-dome","outside-dome") and not 0<=values[1]<len(k.regions):raise ValueError("Invalid dome index")
    if row.command in ("open-gate","close-gate") and not all(0<=v<len(k.regions) for v in values):raise ValueError("Invalid dome pair")
    if row.command=="mood" and not 0<=values[0]<=14:raise ValueError("Invalid mood")
    return layout(row.signature).pack(*result)


def apply(k,changes,script=None):
    if not isinstance(changes,dict) or len(changes)>8192:raise ValueError("Invalid kit event changes")
    if not changes:return None
    rows,names=records(k);mot=None
    for key,values in changes.items():
        if key not in rows:raise ValueError(f"Unknown kit event or text {key}")
        row=rows[key];encoded=encode(k,row,values,names)
        if script is not None:
            if row.source=="objective" and mot is None:mot=Buffer(k.get(k.objective_id))
            dest=mot if row.source=="objective" else script
            if row.signature=="text":dest.put("I",row.address,dest.append_record(encoded))
            else:dest[row.address:row.address+len(encoded)]=encoded
    return bytes(mot) if mot is not None else None


def dialog(host,query=""):
    from gi.repository import Gtk
    from widgets import box,button,dialog as modal,dialog_body,label,pack,pad,scrolled
    from copy import deepcopy
    d=modal("Original mission events",host,860,640);d.add_button("Apply changes",Gtk.ResponseType.OK)
    body=pad(dialog_body(d),12);body.set_spacing(7)
    search=pack(body,Gtk.SearchEntry());search.set_placeholder_text("Search records or enter uses:event1")
    store=Gtk.ListStore(str,str,str);view=Gtk.TreeView(model=store)
    for index,title in ((1,"Kit record"),(2,"Operands or text")):
        cell=Gtk.CellRendererText();cell.set_property("ellipsize",3)
        col=Gtk.TreeViewColumn(title,cell,text=index);col.set_expand(index==2);view.append_column(col)
    pack(body,scrolled(view),True)
    helptext=pack(body,label("Select an original record."));entry=pack(body,Gtk.Entry())
    rows,names=records(host.k);changes=deepcopy(host.p.get("event_edits",{}))
    picker=pack(body,box());slot=pack(picker,Gtk.ComboBoxText());choice=pack(picker,Gtk.ComboBoxText())
    def fill_choices(*_):
        choice.remove_all()
        m,it=view.get_selection().get_selected()
        if it is None or slot.get_active_id() is None:return
        row=rows[m[it][0]];index=int(slot.get_active_id())
        options=names[row.signature[index]]
        fields=entry.get_text().split()
        for name in options:
            if name!="@null" or row.value[index]=="@null":choice.append(name,name)
        if len(fields)<=index or not choice.set_active_id(fields[index]):choice.set_active(0)
    def replace_ref():
        if slot.get_active_id() is None or choice.get_active_id() is None:return
        index=int(slot.get_active_id());fields=entry.get_text().split()
        if index>=len(fields):return
        fields[index]=choice.get_active_id();entry.set_text(" ".join(fields))
    pack(picker,button("Replace reference",replace_ref))
    scene_key=None
    def frame():
        nonlocal scene_key
        key=choice.get_active_id()
        if key in host.k.entities:
            scene_key=key;d.response(2)
        else:helptext.set_text("Choose a placed object to frame it in the map.")
    pack(picker,button("Apply and show in scene",frame))
    slot.connect("changed",fill_choices)
    def format(row):return " ".join(map(str,changes.get(row.key,row.value)))
    def populate(*_):
        q=search.get_text().lower();store.clear()
        for row in rows.values():
            val=format(row)
            if q.startswith("uses:"):
                match=any(kind in names and str(value).lower()==q[5:].strip()
                          for kind,value in zip(row.signature,changes.get(row.key,row.value))) if row.signature!="text" else False
            else:match=q in (row.key+" "+row.label+" "+val).lower()
            if match:store.append([row.key,row.label,val])
    def select(*_):
        m,it=view.get_selection().get_selected()
        if it is None:return
        row=rows[m[it][0]];entry.set_text(format(row));entry.set_sensitive(bool(row.signature) and row.signature!="?")
        slot.remove_all()
        if row.signature not in ("text","?",""):
            for index,(kind,hint) in enumerate(zip(row.signature,operand_labels(row.key.endswith("/when"),row.code,row.signature))):
                if kind in names:slot.append(str(index),f"{index+1} · {hint}")
        slot.set_active(0);picker.set_sensitive(slot.get_active()>=0)
        helptext.set_text("PC labels fit one 530-pixel report line, up to 59 characters. Longer labels end in ... and the project keeps the full text."
                          if host.k.game=="gp1" and row.source=="objective" else "English text" if row.signature=="text" else
                          "Original opcode retained" if row.signature in ("","?") else "  ·  ".join(operand_labels(row.key.endswith("/when"),row.code,row.signature)))
    def set_value(*_):
        m,it=view.get_selection().get_selected()
        if it is None:return
        row=rows[m[it][0]];s=entry.get_text()
        try:
            if row.signature=="text":vals=[s]
            else:
                fields=s.split()
                if len(fields)!=len(row.signature):raise ValueError("Operand count differs from the selected command")
                vals=[v if c in "eEtmT" else int(v) for c,v in zip(row.signature,fields)]
            encode(host.k,row,vals,names)
            if tuple(vals)==row.value:changes.pop(row.key,None)
            else:changes[row.key]=vals
            m[it][2]=format(row);helptext.set_text("Change staged. Apply changes to update the map.")
        except (ValueError,UnicodeError) as e:helptext.set_text(str(e))
    pack(body,button("Set selected value",set_value))
    entry.connect("activate",set_value);view.get_selection().connect("changed",select)
    search.connect("search-changed",populate);search.set_text(query);populate();d.show_all()
    if d.run() in (Gtk.ResponseType.OK,2):
        if host.change(lambda p:p.update(event_edits=changes)) and scene_key:host.frame_reference(scene_key)
    d.destroy()
