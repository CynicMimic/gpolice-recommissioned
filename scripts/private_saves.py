"""Copy completed private probe saves without following aliases or sharing files."""
from pathlib import Path
import hashlib
import os
import stat


def copy_private_saves(source, destination, private_root):
    """Copy owned regular files/directories under private_root into an empty dir.

    Source paths are walked with directory descriptors and O_NOFOLLOW. Symlinks,
    hardlinks, devices and foreign-owned entries are rejected. The caller must
    use a new private output directory and must not launch the game on failure.
    """
    root=Path(private_root).absolute();source=Path(source).absolute();destination=Path(destination).absolute()
    try:parts=source.relative_to(root).parts
    except ValueError:raise ValueError('Save seed must be inside the private probe root') from None
    if not parts or '..' in parts:raise ValueError('Save seed must name a private subdirectory')
    if destination==source or source in destination.parents:raise ValueError('Destination cannot be inside the source')
    if destination.is_symlink() or not destination.is_dir() or any(destination.iterdir()):raise ValueError('Save destination must be an empty new directory')
    directory_flags=os.O_RDONLY|os.O_DIRECTORY|os.O_NOFOLLOW|os.O_CLOEXEC
    descriptor=os.open(root,directory_flags)
    files=[]
    def owned(info):
        if info.st_uid!=os.getuid():raise ValueError('Save seed entries must be owned by the current user')
    def walk(src_fd,dest,relative):
        owned(os.fstat(src_fd))
        for name in sorted(os.listdir(src_fd)):
            info=os.stat(name,dir_fd=src_fd,follow_symlinks=False);owned(info)
            rel=relative/name;out=dest/name
            if stat.S_ISDIR(info.st_mode):
                child=os.open(name,directory_flags,dir_fd=src_fd)
                try:
                    current=os.fstat(child)
                    if (current.st_dev,current.st_ino)!=(info.st_dev,info.st_ino):raise ValueError('Seed directory changed during copy')
                    out.mkdir(mode=0o700);walk(child,out,rel)
                finally:os.close(child)
            elif stat.S_ISREG(info.st_mode) and info.st_nlink==1:
                file_fd=os.open(name,os.O_RDONLY|os.O_NOFOLLOW|os.O_CLOEXEC,dir_fd=src_fd)
                with os.fdopen(file_fd,'rb') as stream:
                    before=os.fstat(stream.fileno());owned(before)
                    if not stat.S_ISREG(before.st_mode) or before.st_nlink!=1 or (before.st_dev,before.st_ino)!=(info.st_dev,info.st_ino):raise ValueError('Seed file changed or is an alias')
                    digest=hashlib.sha256();count=0
                    with out.open('xb') as target:
                        os.fchmod(target.fileno(),0o600)
                        while chunk:=stream.read(1024*1024):target.write(chunk);digest.update(chunk);count+=len(chunk)
                    after=os.fstat(stream.fileno())
                    if (before.st_size,before.st_mtime_ns,before.st_ctime_ns)!=(after.st_size,after.st_mtime_ns,after.st_ctime_ns) or count!=before.st_size:raise ValueError('Seed file changed during copy')
                    files.append({'path':str(rel),'bytes':count,'sha256':digest.hexdigest()})
            else:raise ValueError('Save seeds may contain only regular private files and directories; aliases are forbidden')
    try:
        for part in parts:
            owned(os.fstat(descriptor))
            next_fd=os.open(part,directory_flags,dir_fd=descriptor)
            os.close(descriptor);descriptor=next_fd
        walk(descriptor,destination,Path())
    finally:os.close(descriptor)
    return {'source':str(source),'destination':str(destination),'files':files,'aliases_followed':False}
