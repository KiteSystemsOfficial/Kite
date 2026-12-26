static U meta[2][128];
static U sectorFor(U side){return 1+4096*side;}
// Preserve both original snapshot offsets and the generation headers.
// Only records that no longer fit in the original slots use the extension.
static int snapshotRange(U side,U at,U n,Byte *data,int write){
    if(side>1||at>SECTORS||n>SECTORS-at)return 0;
    if(at<BASE_BLOCKS){
        U first=n<BASE_BLOCKS-at?n:BASE_BLOCKS-at;
        if(!sectors(1,sectorFor(side)+1+at,first,data,write))return 0;
        at+=first;n-=first;data+=first*512;
    }
    if(!n)return 1;
    U extra=EXTRA_START+side*BASE_BLOCKS+(at-BASE_BLOCKS);
    return extra+n<=volumeSectors&&sectors(1,extra,n,data,write);
}
static int blankSide(U i){each(j,128)if(meta[i][j])return 0;return 1;}
static void mountDisk(void){
    volumeSectors=store->capacity;if(!volumeSectors)return;
    each(i,2)if(!sectors(1,sectorFor(i),1,meta[i],0))return;
    char info[100]="KFS / ";numcat(info,volumeSectors/2048);cat(info," MiB / history capacity ");
    numcat(info,learningLimit(volumeSectors));trace(info);
    if(blankSide(0)&&blankSide(1)){
        mounted=1;trace("KFS / new personal volume");return;
    }
    if(meta[0][0]==VAULT_MAGIC||meta[1][0]==VAULT_MAGIC){
        encrypted=locked=1;trace("KFS / encrypted profile locked");return;
    }
    int valid[2]={0};
    each(i,2){
        if(meta[i][0]!=KFS_MAGIC||!k_can_read(meta[i][2])||meta[i][4]!=~meta[i][1])continue;
        if(!snapshotRange(i,0,(meta[i][2]+511)/512,shadow[i],0)){
            // Never overwrite a potentially newer snapshot on a read error.
            badDisk=1;trace("KFS / could not read snapshot, writes stopped");continue;
        }
        if(k_restore_sized(shadow[i],meta[i][3],meta[i][2])&&disk.generation==meta[i][1])valid[i]=1;
    }
    if(!valid[0]&&!valid[1]){clear(&disk,sizeof disk);badDisk=1;trace("KFS / invalid snapshots, read only");return;}
    latest=valid[1]&&(!valid[0]||meta[1][1]>meta[0][1]);
    k_restore_sized(shadow[latest],meta[latest][3],meta[latest][2]);
    lastSaved=disk.generation;mounted=!badDisk;trace("KFS / restored personal volume");
    each(i,2)if(!valid[i])meta[i][0]=0;
}
static int different(Byte *p,Byte *q,U n){
    each(i,n)if(p[i]!=q[i])return 1;return 0;
}
static void commitOne(void){
    if(!mounted||lastSaved==disk.generation)return;
    U side=1-latest,base=sectorFor(side),start=0;
    Byte *d=(Byte*)&disk,*prev=shadow[side];
    U bytes=k_used_bytes(),blocks=(bytes+511)/512;
    if(bytes>sizeof disk)goto failure;
    U *h=meta[side];
    if(encrypted){
        if(locked||!hasKey)goto failure;
        clear(h,512);
        h[0]=VAULT_MAGIC;h[1]=disk.generation;h[2]=bytes;h[4]=~h[1];h[5]=side;
        memcpy(h+6,salt,16);
        if(!randomBytes((Byte*)(h+10),24))goto failure;
        memcpy(prev,d,bytes);
        memset(prev+bytes,0,blocks*512-bytes);
        seal(prev,bytes,(Byte*)h,key);
        if(!snapshotRange(side,0,blocks,prev,1))goto failure;
        start=blocks;
    }
    while(start<blocks){
        U j=start;
        while(j<blocks){
            U n=j==blocks-1?bytes-j*512:512;
            if(meta[side][0]==KFS_MAGIC&&meta[side][2]>=j*512+n&&!different(prev+j*512,d+j*512,n))break;
            memcpy(prev+j*512,d+j*512,n);
            if(n<512)memset(prev+j*512+n,0,512-n);
            j++;
        }
        if(j>start&&!snapshotRange(side,start,j-start,prev+start*512,1))goto failure;
        start=j+1;
    }
    if(refreshCopies){
        // Remove stale tail sectors after a shorter save, including unused
        // sectors after the old logical end. Preserve the other bank first.
        memset(prev+blocks*512,0,(SECTORS-blocks)*512);
        if(blocks<SECTORS&&!snapshotRange(side,blocks,SECTORS-blocks,prev+blocks*512,1))goto failure;
    }
    if(!flushDisk())goto failure;
    if(!encrypted){
        h[0]=KFS_MAGIC;h[1]=disk.generation;h[2]=bytes;h[3]=k_used_hash();h[4]=~h[1];
    }
    if(!sectors(1,base,1,h,1)||!flushDisk())goto failure;
    latest=side;lastSaved=disk.generation;return;
failure:
    mounted=0;badDisk=1;trace("KFS / save failed, writes stopped");
}

static void commitDisk(void){
    if(disk.nlesson>NLESSON||disk.profile.journal.count>MAX_HISTORY||locked){badDisk=1;mounted=0;return;}
    if(refreshCopies&&mounted){
        disk.generation++;commitOne();
        if(!mounted)return;
        disk.generation++;commitOne();
        if(mounted){refreshCopies=0;trace("KFS / both privacy snapshots refreshed");}
    }else commitOne();
}
