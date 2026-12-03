#!/usr/bin/env python3
"""Validate this project's x86 ASI container and list static imports; never load it.
This bounded build-artifact check is not a general PE security scanner or runtime test.
"""
import argparse
import hashlib
import json
import pathlib
import struct

def inspect(data):
    def need(condition,message):
        if not condition: raise ValueError(message)
    def unpack(fmt,offset):
        need(0<=offset<=len(data)-struct.calcsize(fmt),'truncated PE structure')
        return struct.unpack_from(fmt,data,offset)
    need(data[:2]==b'MZ','missing MZ signature')
    pe=unpack('<I',60)[0]
    need(data[pe:pe+4]==b'PE\0\0','missing PE signature')
    machine,nsections,_,_,_,optional_size,flags=unpack('<HHIIIHH',pe+4)
    need(machine==0x14c,'expected i386 machine 0x14c')
    need(flags&0x2000,'expected IMAGE_FILE_DLL')
    opt=pe+24
    need(optional_size>=224 and opt+optional_size<=len(data),'truncated optional header')
    need(unpack('<H',opt)[0]==0x10b,'expected PE32 optional header')
    entry,image_base=unpack('<II',opt+16)[0],unpack('<I',opt+28)[0]
    dllflags=unpack('<H',opt+70)[0]
    need(0<nsections<=96,'invalid section count')
    sections=[]
    for i in range(nsections):
        offset=opt+optional_size+40*i
        name,vsize,va,rawsize,rawptr,_,_,_,_,characteristics=unpack('<8sIIIIIIHHI',offset)
        need(rawsize==0 or rawptr+rawsize<=len(data),'truncated section contents')
        sections.append((name.rstrip(b'\0').decode('ascii'),va,vsize,rawptr,rawsize,characteristics))
    def rva_offset(rva,size=1):
        for _,va,_,ptr,rawsize,_ in sections:
            if va<=rva and rva+size<=va+rawsize: return ptr+rva-va
        raise ValueError('RVA outside file-backed sections')
    need(entry!=0 and any(va<=entry<va+max(vsize,rawsize) and ch&0x20000000 for _,va,vsize,_,rawsize,ch in sections),'entry point is not executable')
    need(unpack('<I',opt+92)[0]>=16,'missing PE data directories')
    need(dllflags&0x40 and dllflags&0x100,'expected ASLR and DEP/NX flags')
    imports=[]
    import_rva,import_size=unpack('<II',opt+104)
    need(import_rva!=0 and import_size>=20,'missing static imports')
    terminated=False
    for i in range(min(import_size//20,4096)):
        descriptor=unpack('<IIIII',rva_offset(import_rva+20*i,20))
        if not any(descriptor): terminated=True;break
        name_offset=rva_offset(descriptor[3])
        end=data.find(b'\0',name_offset,min(len(data),name_offset+256))
        need(end!=-1,'invalid DLL import name')
        name=data[name_offset:end].decode('ascii')
        need(bool(name),'empty DLL import name')
        imports.append(name)
    need(terminated and imports,'unterminated or empty import directory')
    reloc_rva,reloc_size=unpack('<II',opt+96+5*8)
    resource_rva,resource_size=unpack('<II',opt+96+2*8)
    need(reloc_rva and reloc_size and resource_rva and resource_size,'missing relocation/version resource directories')
    rva_offset(reloc_rva,reloc_size);rva_offset(resource_rva,resource_size)
    export_rva,export_size=unpack('<II',opt+96)
    exports=[];export_functions=0
    if export_rva:
        directory=rva_offset(export_rva,40)
        export_functions=unpack('<I',directory+20)[0]
        names=unpack('<I',directory+24)[0];name_rva=unpack('<I',directory+32)[0]
        need(names<=65536,'invalid export name count')
        for i in range(names):
            offset=rva_offset(unpack('<I',rva_offset(name_rva+4*i,4))[0]);end=data.find(b'\0',offset,min(len(data),offset+512))
            need(end!=-1,'unterminated export name');exports.append(data[offset:end].decode('ascii'))
    resource_offset=rva_offset(resource_rva,resource_size)
    resources=data[resource_offset:resource_offset+resource_size]
    signature=resources.find(struct.pack('<I',0xfeef04bd))
    need(signature>=0 and signature+24<=len(resources),'missing fixed version resource')
    file_ms,file_ls=struct.unpack_from('<II',resources,signature+8)
    version=[file_ms>>16,file_ms&65535,file_ls>>16,file_ls&65535]
    return {'format':'PE32 DLL','machine':'i386','machine_hex':'0x014c','bits':32,
            'size_bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),
            'image_base':hex(image_base),'entry_rva':hex(entry),'dll_characteristics':hex(dllflags),
            'aslr':bool(dllflags&0x40),'nx_compatible':bool(dllflags&0x100),
            'sections':[s[0] for s in sections],'imports':imports,
            'relocations':True,'resources':True,'file_version':version,'exports':exports,'export_function_slots':export_functions,
            'scope':'static container/import validation only; not Windows/game execution'}

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('binary',type=pathlib.Path)
    args=parser.parse_args()
    try: print(json.dumps(inspect(args.binary.read_bytes()),indent=2))
    except (ValueError,OSError,UnicodeError) as error: parser.exit(1,f'FAIL: {error}\n')
