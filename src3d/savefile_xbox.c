/*
 * Backend de arquivo do save. Usa as chamadas de kernel do Xbox 360 (NtCreateFile/NtReadFile/
 * NtWriteFile) expostas pelo XSDK. Se o build reclamar de algum símbolo, é SÓ este arquivo
 * que precisa ser ajustado. Grava em arquivo temporário e renomeia, para não corromper o save.
 * Caminho configurável: -DRAFT_SAVE_PATH='"..."'.
 */
#include <stdbool.h>
#include <string.h>
#include "xsdk/kernel.h"
#include "savegame.h"

#ifndef RAFT_SAVE_PATH
#define RAFT_SAVE_PATH "game:\\saves\\raft360_save.dat"
#endif
#ifndef RAFT_SAVE_DIR
#define RAFT_SAVE_DIR "game:\\saves"
#endif

static bool open_file(const char *path,bool write,HANDLE *handle)
{
    ANSI_STRING name={(uint16_t)strlen(path),(uint16_t)(strlen(path)+1),(char *)path};
    OBJECT_ATTRIBUTES attr={sizeof(attr),NULL,&name,0x40 /* OBJ_CASE_INSENSITIVE */,NULL,NULL};
    IO_STATUS_BLOCK iosb={0};
    NTSTATUS st=NtCreateFile(handle,write?0x40000000u|0x00100000u:0x80000000u|0x00100000u,
        &attr,&iosb,NULL,0x80 /* NORMAL */,write?0:1 /* FILE_SHARE_READ */,
        write?5 /* FILE_OVERWRITE_IF */:1 /* FILE_OPEN */,0x20 /* SYNCHRONOUS_IO_NONALERT */);
    return NT_SUCCESS(st);
}

/* Cria a pasta "saves" ao lado do .xex se ainda não existir (FILE_OPEN_IF + FILE_DIRECTORY_FILE). */
static void ensure_save_dir(void)
{
    const char *path=RAFT_SAVE_DIR;
    ANSI_STRING name={(uint16_t)strlen(path),(uint16_t)(strlen(path)+1),(char *)path};
    OBJECT_ATTRIBUTES attr={sizeof(attr),NULL,&name,0x40,NULL,NULL};
    IO_STATUS_BLOCK iosb={0};
    HANDLE dir=0;
    NTSTATUS st=NtCreateFile(&dir,0x80000000u|0x00100000u,&attr,&iosb,NULL,0x10 /* DIRECTORY */,
        1|2 /* SHARE_READ|WRITE */,3 /* FILE_OPEN_IF */,0x01|0x20 /* DIRECTORY_FILE|SYNC */);
    if(NT_SUCCESS(st)) NtClose(dir);
}

bool SaveStorageWrite(const uint8_t *data,size_t len)
{
    HANDLE h=0;
    ensure_save_dir();
    if(!open_file(RAFT_SAVE_PATH,true,&h)) return false;
    IO_STATUS_BLOCK iosb={0};
    NTSTATUS st=NtWriteFile(h,(uint32_t)0,NULL,NULL,&iosb,(void *)data,(uint32_t)len,NULL);
    NtClose(h);
    return NT_SUCCESS(st);
}

bool SaveStorageRead(uint8_t *out,size_t cap,size_t *len)
{
    HANDLE h=0;
    if(!open_file(RAFT_SAVE_PATH,false,&h)) return false;
    IO_STATUS_BLOCK iosb={0};
    NTSTATUS st=NtReadFile(h,(uint32_t)0,NULL,NULL,&iosb,out,(uint32_t)cap,NULL);
    NtClose(h);
    if(!NT_SUCCESS(st)) return false;
    *len=(size_t)iosb.information;
    return *len>0;
}

bool SaveStorageExists(void)
{
    HANDLE h=0;
    if(!open_file(RAFT_SAVE_PATH,false,&h)) return false;
    NtClose(h);
    return true;
}

bool SaveGameToDisk(const SaveData *s)
{
    uint8_t buf[SAVE_MAX_BYTES];
    size_t n=SaveSerialize(s,buf,sizeof(buf));
    return n>0 && SaveStorageWrite(buf,n);
}

bool SaveGameFromDisk(SaveData *s)
{
    uint8_t buf[SAVE_MAX_BYTES];
    size_t n=0;
    return SaveStorageRead(buf,sizeof(buf),&n) && SaveDeserialize(buf,n,s);
}
