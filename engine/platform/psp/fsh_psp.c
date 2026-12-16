/*
fsh_psp.c - PSP filesystem helper
Copyright (C) 2022 Sergey Galushko

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/
#include <pspiofilemgr.h>
#include "common.h"
#include "fsh_psp.h"

#define FSH_MAX_PATH		128
#define FSH_EMPTY_STRING	"*empty*"

typedef struct fsh_path_s
{
	char		path[FSH_MAX_PATH];
	int		fsize;
	uint		hashvalue;
	struct fsh_path_s	*nexthash;
}fsh_path_t;

typedef struct fsh_handle_s
{
	qboolean	ready;
	volatile qboolean	need_rebuild;
	qboolean	incomplete;
	qboolean	in_p5;
	int		count;
	char		folderpath[PATH_MAX];
	int		folderpath_size;
	uint		empty_hash;
	int		pathlist_size;
	int		hashlist_size;
	fsh_path_t	*pathlist;
	fsh_path_t	**hashlist;
	struct fsh_handle_s	*next;
}fsh_handle_t;

static fsh_handle_t	*fsh_poolchain = NULL;

static const char *FSH_StripFolderPath( const fsh_handle_t *handle, const char *path )
{
	if( !handle || !path || handle->folderpath_size <= 0 )
		return NULL;
	if( !Q_strnicmp( path, "./", 2 ))
		path += 2;
	if( Q_strnicmp( path, handle->folderpath, handle->folderpath_size ))
		return NULL;
	if( path[handle->folderpath_size] != '/' )
		return NULL;
	return path + handle->folderpath_size + 1;
}

static void FSH_ReleaseArrays( fsh_handle_t *handle )
{
	if( !handle )
		return;
	if( handle->in_p5 )
	{
		if( handle->pathlist )
			P5Ram_Free( handle->pathlist );
		if( handle->hashlist )
			P5Ram_Free( handle->hashlist );
	}
	else
	{
		free( handle->pathlist );
		free( handle->hashlist );
	}
	handle->pathlist = NULL;
	handle->hashlist = NULL;
	handle->count = 0;
	handle->ready = false;
	handle->incomplete = false;
}

static int FSH_ScanDir( fsh_handle_t *handle, const char *path );

static qboolean FSH_Populate( fsh_handle_t *handle )
{
	size_t path_bytes, hash_bytes;

	if( !handle )
		return false;

	path_bytes = (size_t)handle->pathlist_size * sizeof( fsh_path_t );
	hash_bytes = (size_t)handle->hashlist_size * sizeof( fsh_path_t * );

	handle->in_p5 = true;
	handle->pathlist = P5Ram_Alloc( path_bytes, 1 );
	if( handle->pathlist )
		handle->hashlist = P5Ram_Alloc( hash_bytes, 1 );

	if( !handle->pathlist || !handle->hashlist )
	{
		FSH_ReleaseArrays( handle );
		handle->in_p5 = false;
		handle->pathlist = (fsh_path_t *)calloc( 1, path_bytes );
		handle->hashlist = (fsh_path_t **)calloc( 1, hash_bytes );
		if( !handle->pathlist || !handle->hashlist )
		{
			FSH_ReleaseArrays( handle );
			return false;
		}
	}

	handle->count = 0;
	handle->incomplete = false;
	handle->ready = false;
	handle->need_rebuild = false;

	if( FSH_ScanDir( handle, handle->folderpath ) < 0 )
	{
		FSH_ReleaseArrays( handle );
		return false;
	}

	handle->ready = true;
	return true;
}

static qboolean FSH_EnsureReady( fsh_handle_t *handle )
{
	if( !handle )
		return false;
	if( handle->need_rebuild )
		return FSH_Populate( handle );
	return ( handle->ready && handle->pathlist && handle->hashlist );
}

/*
================
FSH_AddHash
================
*/
_inline void FSH_AddHash( fsh_path_t **hashlist, uint hash, fsh_path_t *fptr )
{
	fptr->hashvalue = hash;
	fptr->nexthash = hashlist[hash];
	hashlist[hash] = fptr;
}

/*
================
FSH_RemoveHash
================
*/
_inline void FSH_RemoveHash( fsh_path_t **hashlist, uint hash, fsh_path_t *fptr )
{
	fsh_path_t	**fptr_prev;

	for( fptr_prev = &hashlist[hash]; *fptr_prev != NULL; fptr_prev = &( *fptr_prev )->nexthash )
	{
		if( *fptr_prev == fptr )
		{
			*fptr_prev = fptr->nexthash;
			break;
		}
	}
}

/*
================
FSH_AddFilePath
================
*/
int FSH_AddFilePathWs( fsh_handle_t *handle, const char *path, int size )
{
	uint		hash;
	fsh_path_t	*fptr;
	const char	*strip_path;

	if( !handle )
		return -2;

	if( handle->need_rebuild )
		FSH_Populate( handle );

	if( !handle->pathlist || !handle->hashlist )
		return -2;

	strip_path = FSH_StripFolderPath( handle, path );
	if( !strip_path )
		return -2;

	if( Q_strlen( strip_path ) >= FSH_MAX_PATH )
	{
		handle->incomplete = true;
		return -1;
	}

	hash = COM_HashKey( strip_path, handle->hashlist_size );

	if( handle->ready && handle->count > 0 )
	{
		// see if already added
		for( fptr = handle->hashlist[hash]; fptr != NULL; fptr = fptr->nexthash )
		{
			if( !Q_stricmp( fptr->path, strip_path ))
			{
				fptr->fsize = size;
				return fptr - handle->pathlist; // index
			}
		}

		// find empty
		for( fptr = handle->hashlist[handle->empty_hash]; fptr != NULL; fptr = fptr->nexthash )
		{
			if( !Q_stricmp( fptr->path, FSH_EMPTY_STRING ))
			{
				Q_strncpy( fptr->path, strip_path, FSH_MAX_PATH );

				// file size
				fptr->fsize = size;

				// remove empty from hash table
				FSH_RemoveHash( handle->hashlist, handle->empty_hash, fptr );

				// add to hash table
				FSH_AddHash( handle->hashlist, hash, fptr );

				return fptr - handle->pathlist; // index
			}
		}
	}

	// create new
	if( handle->count + 1 >= handle->pathlist_size )
	{
		handle->incomplete = true;
		return -1;
	}

	fptr = &handle->pathlist[handle->count];
	Q_strncpy( fptr->path, strip_path, FSH_MAX_PATH );

	// file size
	fptr->fsize = size;

	// add to hash table
	FSH_AddHash( handle->hashlist, hash, fptr );

	handle->count++;

	return fptr - handle->pathlist; // index
}

/*
================
FSH_RemoveFilePath
================
*/
int FSH_RemoveFilePath( fsh_handle_t *handle, const char *path )
{
	uint		hash;
	fsh_path_t	*fptr;
	const char	*strip_path;

	if( !FSH_EnsureReady( handle ) || !handle->count )
		return -2;

	strip_path = FSH_StripFolderPath( handle, path );
	if( !strip_path )
		return -2;

	hash = COM_HashKey( strip_path, handle->hashlist_size );

	for( fptr = handle->hashlist[hash]; fptr != NULL; fptr = fptr->nexthash )
	{
		if( !Q_stricmp( fptr->path, strip_path ))
		{
			memset( fptr->path, 0, FSH_MAX_PATH );
			Q_strncpy( fptr->path, FSH_EMPTY_STRING, FSH_MAX_PATH );
			fptr->fsize = -3; // undefined

			// remove from hash table
			FSH_RemoveHash( handle->hashlist, hash, fptr );

			// add empty to hash table
			FSH_AddHash( handle->hashlist, handle->empty_hash, fptr );

			return fptr - handle->pathlist; // index
		}
	}

	return -1;
}

/*
================
FSH_RenameFilePath
================
*/
int FSH_RenameFilePath( fsh_handle_t *handle, const char *oldname, const char *newname )
{
	uint		hash;
	fsh_path_t	*fptr;
	const char	*strip_old, *strip_new;

	if( !FSH_EnsureReady( handle ) || !handle->count )
		return -2;

	strip_old = FSH_StripFolderPath( handle, oldname );
	strip_new = FSH_StripFolderPath( handle, newname );
	if( !strip_old || !strip_new )
		return -2;

	if( Q_strlen( strip_new ) >= FSH_MAX_PATH )
	{
		FSH_RemoveFilePath( handle, oldname );
		handle->incomplete = true;
		return -1;
	}

	hash = COM_HashKey( strip_old, handle->hashlist_size );

	for( fptr = handle->hashlist[hash]; fptr != NULL; fptr = fptr->nexthash )
	{
		if( !Q_stricmp( fptr->path, strip_old ))
		{
			memset( fptr->path, 0, FSH_MAX_PATH );
			Q_strncpy( fptr->path, strip_new, FSH_MAX_PATH );

			// remove old from hash table
			FSH_RemoveHash( handle->hashlist, hash, fptr );

			// add new to hash table
			hash = COM_HashKey( strip_new, handle->hashlist_size );
			FSH_AddHash( handle->hashlist, hash, fptr );

			return fptr - handle->pathlist; // index;
		}
	}

	return -1;
}

/*
================
FSH_FindSize
================
*/
int FSH_FindSize( fsh_handle_t *handle, const char *path )
{
	uint		hash;
	fsh_path_t	*fptr;
	const char	*strip_path;

	if( !FSH_EnsureReady( handle ) || !handle->count )
		return -2;

	strip_path = FSH_StripFolderPath( handle, path );
	if( !strip_path )
		return -2;

	hash = COM_HashKey( strip_path, handle->hashlist_size );

	for( fptr = handle->hashlist[hash]; fptr != NULL; fptr = fptr->nexthash )
	{
		if( !Q_stricmp( fptr->path, strip_path ))
			return fptr->fsize;
	}

	return handle->incomplete ? -2 : -1;
}

/*
================
FSH_Find
================
*/
int FSH_Find( fsh_handle_t *handle, const char *path )
{
	uint		hash;
	fsh_path_t	*fptr;
	const char	*strip_path;

	if( !FSH_EnsureReady( handle ) || !handle->count )
		return -2;

	strip_path = FSH_StripFolderPath( handle, path );
	if( !strip_path )
		return -2;

	hash = COM_HashKey( strip_path, handle->hashlist_size );

	for( fptr = handle->hashlist[hash]; fptr != NULL; fptr = fptr->nexthash )
	{
		if( !Q_stricmp( fptr->path, strip_path ))
			return fptr - handle->pathlist; // index
	}

	return handle->incomplete ? -2 : -1;
}

/*
================
FSH_ScanDir
================
*/
static int FSH_ScanDir( fsh_handle_t *handle, const char *path )
{
	SceUID		dir;
	SceIoDirent	entry;
	char		temp[FSH_MAX_PATH + PATH_MAX];
	int		result, len;
	int		fsize;

	if(( dir = sceIoDopen( path )) < 0 )
		return -1;

	result = 0;

	// iterate through the directory
	while( 1 )
	{
		// zero the dirent, to avoid possible problems with sceIoDread
		memset( &entry, 0, sizeof( SceIoDirent ));
		if( sceIoDread( dir, &entry ) <= 0 )
			break;

		// ignore the virtual directories
		if( !Q_stricmp( entry.d_name, "." ) || !Q_stricmp( entry.d_name, ".." ))
			continue;

		len = Q_snprintf( temp, sizeof( temp ), "%s/%s", path, entry.d_name );
		if( len < 0 || len >= (int)sizeof( temp ))
		{
			handle->incomplete = true;
			continue;
		}

		if( FIO_S_ISDIR( entry.d_stat.st_mode ))
			result = FSH_ScanDir( handle, temp );
		else if( FIO_S_ISREG( entry.d_stat.st_mode ))
		{
			if( entry.d_stat.st_size <= __INT_MAX__ )
				fsize = ( int )entry.d_stat.st_size;
			else fsize = -3; // undefined

			if( FSH_AddFilePathWs( handle, temp, fsize ) == -1 )
				handle->incomplete = true;
		}
		else continue;
		if( result < 0 ) break;
	}
	sceIoDclose( dir );

	return result;
}

/*
================
FSH_Create
================
*/
fsh_handle_t *FSH_Create( const char *path, int maxfiles )
{
	fsh_handle_t	*handle;

	if( maxfiles <= 0 )
		return NULL;

	handle = (fsh_handle_t *)calloc( 1, sizeof( fsh_handle_t ));
	if( !handle )
		return NULL;

	handle->pathlist_size = maxfiles;
	handle->hashlist_size = ( maxfiles >> 2 ) > 0 ? ( maxfiles >> 2 ) : 1;
	handle->empty_hash = COM_HashKey( FSH_EMPTY_STRING, handle->hashlist_size );

	if( !Q_strnicmp( path, "./", 2 ))
		path += 2;

	Q_strncpy( handle->folderpath, path, sizeof( handle->folderpath ));
	handle->folderpath_size = Q_strlen( handle->folderpath );

	if( !FSH_Populate( handle ))
	{
		free( handle );
		return NULL;
	}

	handle->next = fsh_poolchain;
	fsh_poolchain = handle;

	return handle;
}

/*
================
FSH_Shutdown
================
*/
void FSH_Free( fsh_handle_t *handle )
{
	fsh_handle_t **link;

	if( !handle )
		return;

	for( link = &fsh_poolchain; *link; link = &(*link)->next )
	{
		if( *link == handle )
		{
			*link = handle->next;
			break;
		}
	}

	FSH_ReleaseArrays( handle );
	free( handle );
}

void FSH_OnPowerSuspend( void )
{
	fsh_handle_t *handle;

	for( handle = fsh_poolchain; handle != NULL; handle = handle->next )
	{
		if( handle->in_p5 )
		{
			handle->ready = false;
			handle->pathlist = NULL;
			handle->hashlist = NULL;
			handle->count = 0;
			handle->need_rebuild = false;
		}
	}
}

void FSH_OnPowerResume( void )
{
	fsh_handle_t *handle;

	for( handle = fsh_poolchain; handle != NULL; handle = handle->next )
	{
		if( handle->in_p5 )
			handle->need_rebuild = true;
	}
}
