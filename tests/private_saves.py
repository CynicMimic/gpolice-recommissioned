#!/usr/bin/env python3
"""Private seed copies preserve sources and reject filesystem aliases."""
from pathlib import Path
import os
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from private_saves import copy_private_saves

class PrivateSaveCopies(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(prefix='gp-save-copy-test-')
        self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)/'local';self.root.mkdir()
        self.seed=self.root/'completed'/'saves';self.seed.mkdir(parents=True)
        self.destination=self.root/'new'/'saves';self.destination.mkdir(parents=True)
        self.config=self.seed/'GPOLICE.CFG';self.config.write_text('FX_Vol = 4\n')
    def copy(self,source=None):
        return copy_private_saves(source or self.seed,self.destination,self.root)
    def test_independent_copy_and_metadata(self):
        marker=self.seed/'.hle-overlay'/'deleted'/'old.cfg' / '.deleted'
        marker.parent.mkdir(parents=True);marker.touch()
        before=self.config.stat();data=self.config.read_bytes()
        report=self.copy()
        self.assertEqual(self.config.read_bytes(),data)
        after=self.config.stat()
        self.assertEqual((before.st_ino,before.st_mtime_ns,before.st_mode),(after.st_ino,after.st_mtime_ns,after.st_mode))
        copied=self.destination/'GPOLICE.CFG'
        self.assertEqual(copied.read_bytes(),data)
        self.assertNotEqual(before.st_ino,copied.stat().st_ino)
        self.assertTrue((self.destination/marker.relative_to(self.seed)).is_file())
        self.assertEqual(len(report['files']),2)
        copied.write_text('FX_Vol = 2\n');self.assertEqual(self.config.read_bytes(),data)
    def test_file_symlink(self):
        (self.seed/'alias').symlink_to(self.config)
        with self.assertRaises(ValueError):self.copy()
    def test_directory_symlink(self):
        (self.seed/'alias').symlink_to(self.root,target_is_directory=True)
        with self.assertRaises(ValueError):self.copy()
    def test_source_parent_symlink(self):
        alias=self.root/'alias';alias.symlink_to(self.seed.parent,target_is_directory=True)
        with self.assertRaises(OSError):self.copy(alias/'saves')
    def test_hardlink(self):
        os.link(self.config,self.seed/'linked')
        with self.assertRaises(ValueError):self.copy()
    def test_nonregular_file(self):
        os.mkfifo(self.seed/'fifo')
        with self.assertRaises(ValueError):self.copy()
    def test_outside_private_root(self):
        with self.assertRaises(ValueError):self.copy(Path(self.temp.name))
    def test_nonempty_destination(self):
        (self.destination/'existing').write_text('preserve')
        with self.assertRaises(ValueError):self.copy()
        self.assertEqual((self.destination/'existing').read_text(),'preserve')

if __name__=='__main__':unittest.main()
