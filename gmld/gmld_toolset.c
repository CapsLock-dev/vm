#include "gmld_defs.h"
#include "gmld_toolset.h"

#include "format.h" 
#include "logger.h"

#include <stdlib.h> 
#include <string.h>

static bool gmld_check_symtab(const uint8_t*file, const gm_sectable_entry*symtab);
static bool gmld_check_reloctab(const uint8_t*file, const gm_sectable_entry*symtab);

bool gmld_check_format(const uint8_t*file, size_t buflen)
{
	if(buflen<GM_HEADER_SIZE+sizeof(gm_sectable_header))
	{
		LOG_DEBUG("Invalid file size");
		return false;
	}
	for(size_t i=0; i<sizeof(GM_MAGIC); i++)
		if(file[i]!=GM_MAGIC[i])
		{
			LOG_DEBUG("GM_MAGIC not in the file");
			return false;
		}
	size_t*codelen=(void*)(file+16);
	if(buflen-GM_HEADER_SIZE!=(*codelen))
	{
		LOG_ERROR("code length doesn't match");
		LOG_ERROR("%zu (in gm file header) != %zu (in reality)", *codelen, buflen-GM_HEADER_SIZE);
		return false;
	}
	gm_sectable_header*sechead=(void*)(file+GM_HEADER_SIZE);
	if(sechead->seccounter==0) return true;
	if(buflen<(GM_HEADER_SIZE+sizeof(gm_sectable_header)+sizeof(gm_sectable_entry)*sechead->seccounter))
	{
		LOG_ERROR("file can not fit its section table");
		LOG_ERROR("%zu < %zu", buflen, GM_HEADER_SIZE+sizeof(gm_sectable_header)+sizeof(gm_sectable_entry)*sechead->seccounter);
		return false;
	}
	if(buflen<=sechead->strtable_offset)
	{
		LOG_ERROR("sectable string table is OOB");
		LOG_ERROR("strtable offset by %zu", sechead->strtable_offset);
		return false;
	}
	if(sechead->sectable_offset!=(GM_HEADER_SIZE+sizeof(gm_sectable_header)))
	{
		LOG_ERROR("non-standard sectable location ... unsupported");
		LOG_ERROR("%zu instead of %zu", sechead->sectable_offset, GM_HEADER_SIZE+sizeof(gm_sectable_header));
		return false;
	}
	char*rptr=(void*)(file+sechead->strtable_offset);
	for(size_t i=0; i<sechead->seccounter; i++)
	{
		while(1)
		{
			if((uint8_t*)rptr-file>=buflen)
			{
				LOG_ERROR("went OOB while parsing strtable");
				LOG_ERROR("parsing for #%zu section", i);
				return false;
			}
			if(*rptr=='\0') {rptr++; break;}
			rptr++;
		}
	} //rptr now points at first byte after strtable
	if(sechead->strtable_size!=((uint8_t*)rptr-(file+sechead->strtable_offset))) //0 1 2 3 4 5 6 7
	{
		LOG_ERROR("string table size is invalid");
		LOG_ERROR("%zu (in header) != %zu (in reality)", sechead->strtable_size, (uint8_t*)rptr-(file+sechead->strtable_offset));
	}
	gm_sectable_entry*entr=(void*)(file+sechead->sectable_offset);
	for(size_t i=0; i<sechead->seccounter; i++)
	{
		if(entr->offset<sechead->strtable_offset)
		{
			LOG_ERROR("section data overlaps with section table");
			LOG_ERROR("%zu (section start) < %zu (sectable end)", entr->offset, sechead->strtable_offset);
			return false;
		}
		if(entr->offset<(sechead->strtable_offset+sechead->strtable_size))
		{
			LOG_ERROR("section data overlaps with section string table");
			LOG_ERROR("%zu (section start) < %zu (string table end)", entr->offset, sechead->strtable_offset+sechead->strtable_size);
			return false;
		}
		if(entr->offset>=buflen)
		{
			LOG_ERROR("section offset is OOB");
			return false;
		}
		if((entr->offset+entr->length)>buflen)
		{
			LOG_ERROR("section data goes OOB");
			return false;
		}
		entr++;
	}
	return true;
}

uint8_t*gmld_update_abi(const uint8_t*loaded, size_t*reslength)
{
	uint8_t header[GM_HEADER_SIZE];
	memcpy(header, loaded, sizeof(header));

	//header[4]=GM_ABI_VERSION_OVERRIDE;
	gm_put_u32(header+4, GM_ABI_VERSION_OVERRIDE);

	uint8_t*textdata=(uint8_t*)loaded+GM_HEADER_SIZE;
	
	const char secname[]=".text_test_section";

	gm_sectable_header shd=
	{
		.seccounter=1,
		.sectable_offset=GM_HEADER_SIZE+sizeof(gm_sectable_header),
		.strtable_offset=GM_HEADER_SIZE+sizeof(gm_sectable_header)+sizeof(gm_sectable_entry),
		.strtable_size=sizeof(secname)
	};
	
	gm_sectable_entry textsection=
	{
		.stype=GMLD_TEXT,
		.sflags=GMLD_EXECUTE||GMLD_ENTRY||GMLD_READ,
		.offset=shd.strtable_offset+sizeof(secname),
		.length=gm_get_u64(header+16),
		.entries=0
	};

	uint8_t*out=malloc(sizeof(header)
				+sizeof(shd)
				+sizeof(textsection)
				+shd.strtable_size
				+textsection.length);

	gm_put_u64(header+16, sizeof(shd)+sizeof(textsection)+shd.strtable_size+textsection.length);

	if(!out)
	{
		LOG_ERROR("could'n malloc output buffer");
		LOG_DEBUG("returning NULL");
		return NULL;
	}
	size_t outptr=0;
	memcpy(out+outptr, header, sizeof(header));
	outptr+=sizeof(header) ;
	memcpy(out+outptr, &shd, sizeof(shd));
	outptr+=sizeof(gm_sectable_header);
	memcpy(out+outptr, &textsection, sizeof(textsection));
	outptr+=sizeof(textsection);
	memcpy(out+outptr, secname, shd.strtable_size);
	outptr+=shd.strtable_size;
	memcpy(out+outptr, textdata, textsection.length);

	(*reslength)= sizeof(header)
				+sizeof(shd)
				+sizeof(textsection)
				+shd.strtable_size
				+textsection.length;

	return out;
}

bool gmld_parse_symtab(GmSection*symtab, GmSection*reftable)
{
	uint8_t*buf=symtab->data.raw, *bptr;
	bptr=buf;

	GmSymbol*smbs=malloc(sizeof(GmSymbol)*symtab->entries_count);
	if(!smbs) { LOG_ERROR("couldn't malloc GmSymbol buffer"); LOG_DEBUG("for %zu entries", symtab->entries_count); return false; };
	for(size_t i=0; i<symtab->entries_count; i++)
	{
		gm_symtab_entry entry=*((gm_symtab_entry*)bptr);
		smbs[i]=(GmSymbol)
		{
			.ssem=entry.ssem,
			.stype=entry.stype,
			.target=reftable+entry.ssecindex,
			.offset=entry.offset,
			.size=entry.size,
			.syminfo=entry.syminfo
		};
		bptr+=sizeof(gm_symtab_entry);
	}
	for(size_t i=0; i<symtab->entries_count; i++)
	{
		size_t len=strlen(bptr)+1;
		smbs[i].name=malloc(len);
		memcpy(smbs[i].name, bptr, len);
		if(!smbs[i].name)
		{
			LOG_ERROR("couldn't allocate string buffer");
			LOG_DEBUG("for \"%s\"", bptr);
			for(size_t i1=0; i1<i; i1++)
				free(smbs[i1].name);
			free(smbs);
			return false;
		}
		bptr+=len;
	}
	symtab->data.symbols=smbs;
	symtab->length=0;
	return true;
}

bool gmld_parse_reloctab(GmSection*reloctab, GmSection*reftable)
{
	uint8_t*buf=reloctab->data.raw, *bptr;
	bptr=buf;

	GmRelocation*rels=malloc(sizeof(GmRelocation)*reloctab->entries_count);
	if(!rels) { LOG_ERROR("couldn't malloc GmRelocation buffer"); LOG_DEBUG("for %zu entries", reloctab->entries_count); return false; };
	for(size_t i=0; i<reloctab->entries_count; i++)
	{
		gm_reltab_entry entry=*((gm_reltab_entry*)bptr);
		rels[i]=(GmRelocation)
		{
			.reqs=entry.reqs,
			.offset=entry.target_offset,
			.target=reftable+entry.target_secid
		};
		bptr+=sizeof(gm_reltab_entry);
	}
	for(size_t i=0; i<reloctab->entries_count; i++)
	{
		size_t len=strlen(bptr)+1;
		rels[i].requested_symbol=malloc(len);
		if(!rels[i].requested_symbol) { LOG_ERROR("couldn't allocate string buffer"); LOG_DEBUG("for \"%s\"", (char*)bptr);
			for(size_t i1=0; i1<i; i1++)
				free(rels[i1].requested_symbol);
			free(rels);
			return false;
		}
		memcpy(rels[i].requested_symbol, bptr, len);
		bptr+=len;
	}
	reloctab->data.relocations=rels;
	reloctab->length=0;
	return true;
}

GmSection*gmld_parse_sections(const uint8_t*file, size_t*seccount)
{
	uint8_t header[GM_HEADER_SIZE];
	memcpy(header, (uint8_t*)file, GM_HEADER_SIZE);
	gm_sectable_header sechead;
	sechead=*((gm_sectable_header*)(void*)(file+GM_HEADER_SIZE));
	//memcpy(&sechead, (uint8_t*)file+GM_HEADER_SIZE, sizeof(sechead));

	gm_sectable_entry*secptr=(void*)((uint8_t*)file+sechead.sectable_offset);
	char*secnameptr=(void*)((uint8_t*)file+sechead.strtable_offset);

	GmSection*ret=malloc(sizeof(GmSection)*sechead.seccounter);
	if(!ret)
	{
		LOG_ERROR("failed to allocate return GmSection buffer");
		LOG_DEBUG("%zu sections claimed to be there by the header", sechead.seccounter);
		return NULL;
	}

	for(size_t i=0; i<sechead.seccounter; i++)
	{
		ret[i].stype=secptr->stype;
		ret[i].sflags=secptr->sflags;
		ret[i].length=secptr->length;
		ret[i].entries_count=secptr->entries;
		//ret[i].sname=secnameptr;
		ret[i].sname=malloc(strlen(secnameptr)+1);
		if(!ret[i].sname)
		{
			LOG_ERROR("failed to allocate secname string");
			LOG_DEBUG("of length %zu", strlen(secnameptr)+1);
			for(size_t i1=0; i1<i; i1++)
				free(ret[i1].sname);
			free(ret);
			return NULL;
		}
		memcpy(ret[i].sname, secnameptr, strlen(secnameptr)+1);
		ret[i].data.raw=(uint8_t*)file+secptr->offset;
		ret[i].infile_index=i;

		secptr++;
		secnameptr+=(strlen(secnameptr)+1);
	}
	(*seccount)=sechead.seccounter;
	return ret;
}

bool gmld_parse_full(const uint8_t*file, GmFile*result)
{
	GmSection*parseattempt;
	size_t ct;
	parseattempt=gmld_parse_sections(file, &ct);
	if(!parseattempt)
	{
		LOG_ERROR("sections couldn't be parsed, returning FALSE");
		return false;
	}
	result->sections=parseattempt;
	result->seccount=ct;
	memcpy(result->header, (uint8_t*)file, GM_HEADER_SIZE);
	for(size_t i=0; i<result->seccount; i++)
		switch(result->sections[i].stype)
		{
			case(GMLD_SYMTAB):
			{
				if(!gmld_parse_symtab(result->sections+i, result->sections)) {
					LOG_ERROR("couldn't parse symtab section");
					LOG_DEBUG("when parsing \"%s\" (under index %zu)", result->sections[i].sname, i);
					LOG_INFO("unparsed symtab sections have non-zero length");
					return false;
				}
				break;
			}
			case(GMLD_RELOCTAB):
			{
				if(!gmld_parse_reloctab(result->sections+i, result->sections)) {
					LOG_ERROR("couldn't parse reloctab section");
					LOG_DEBUG("when parsing \"%s\" (under index %zu)", result->sections[i].sname, i);
					LOG_INFO("unparsed reloctab sections have non-zero length");
					return false;
				}
				break;
			}
			default: continue;
		}
	return true;
}

static size_t gmld_section_length(const GmSection*source)
{
	switch(source->stype)
	{
		case(GMLD_SYMTAB):
		{
			if(source->length) return source->length;
			size_t ln=0;
			for(size_t i=0; i<source->entries_count; i++)
				ln+=(strlen(source->data.symbols[i].name)+1);
			ln+=(source->entries_count)*sizeof(gm_symtab_entry);
			return ln;
		}
		case(GMLD_RELOCTAB):
		{
			if(source->length) return source->length;
			size_t ln=0;
			for(size_t i=0; i<source->entries_count; i++)
				ln+=(strlen(source->data.relocations[i].requested_symbol)+1);
			ln+=(source->entries_count)*sizeof(gm_reltab_entry);
			return ln;
		}
		default:
		{ 
			return source->length;
		}
	}
}

static uint8_t*gmld_make_raw(const GmSection* source, size_t*outsize) //ALWAYS allocates new buffer
{
	switch(source->stype)
	{
		case(GMLD_SYMTAB):
		{
			if(source->length)
			{
				(*outsize)=source->length; //using raw processing
				uint8_t*ret=malloc(source->length);
				if(!ret)
				{
					LOG_ERROR("couldn't malloc return buffer");
					LOG_WARNING("trying to process unparsed symtab of length %zu", source->length);
					return NULL;
				}
				memcpy(ret, source->data.raw, source->length);
				return ret;
			}
			(*outsize)=gmld_section_length(source);
			uint8_t*ret=malloc(*outsize);
			if(!ret)
			{
				LOG_ERROR("couldn't malloc return buffer");
				return NULL;
			}
			uint8_t*pptr=ret;
			for(size_t i=0; i<source->entries_count; i++)
			{
				gm_symtab_entry empl=
				{
					.ssem=source->data.symbols[i].ssem,
					.stype=source->data.symbols[i].stype,
					.ssecindex=source->data.symbols[i].target->infile_index, //causes invalid read after GmFile->sections is reallocated
					.offset=source->data.symbols[i].offset,
					.size=source->data.symbols[i].size,
					.syminfo=source->data.symbols[i].syminfo
				};
				memcpy(pptr, &empl, sizeof(gm_symtab_entry));
				pptr+=sizeof(gm_symtab_entry);
			}
			for(size_t i=0; i<source->entries_count; i++)
			{
				memcpy(pptr, source->data.symbols[i].name, strlen(source->data.symbols[i].name)+1);
				pptr+=strlen(source->data.symbols[i].name)+1;
			}
			return ret;
		}
		case(GMLD_RELOCTAB):
		{
			if(source->length)
			{
				(*outsize)=source->length; //using raw processing
				uint8_t*ret=malloc(source->length);
				if(!ret)
				{
					LOG_ERROR("couldn't malloc return buffer");
					LOG_WARNING("trying to process unparsed symtab of length %zu", source->length);
					return NULL;
				}
				memcpy(ret, source->data.raw, source->length);
				return ret;
			}
			(*outsize)=gmld_section_length(source);
			uint8_t*ret=malloc(*outsize);
			if(!ret)
			{
				LOG_ERROR("couldn't malloc return buffer");
				return NULL;
			}
			uint8_t*pptr=ret;
			for(size_t i=0; i<source->entries_count; i++)
			{
				gm_reltab_entry entr=
				{
					.target_secid=source->data.relocations[i].target->infile_index,
					.target_offset=source->data.relocations[i].offset,
					.reqs=source->data.relocations[i].reqs
				};
				memcpy(pptr, &entr, sizeof(gm_reltab_entry));
				pptr+=sizeof(gm_reltab_entry);
			}
			for(size_t i=0; i<source->entries_count; i++)
			{
				memcpy(pptr, source->data.relocations[i].requested_symbol, strlen(source->data.relocations[i].requested_symbol)+1);
				pptr+=strlen(source->data.relocations[i].requested_symbol)+1;
			}
			return ret;
		}
		default:
		{ //should not genrally be called because it's unnecessary allocation
			(*outsize)=source->length;
			uint8_t*ret=malloc(source->length);
			if(!ret)
			{
				LOG_ERROR("couldn't malloc return buffer");
				return NULL;
			}
			memcpy(ret, source->data.raw, source->length);
			return ret;
		}
	}
}

uint8_t*gmld_collect_file(const GmFile* source, size_t*ressize)
{
	size_t total_size=GM_HEADER_SIZE, strts=0;
	total_size+=sizeof(gm_sectable_header);
	for(size_t i=0; i<source->seccount; i++)
	{
		total_size+=sizeof(gm_sectable_entry);
		//total_size+=source->sections[i].length;
		total_size+=gmld_section_length(&(source->sections[i]));
		total_size+=strlen(source->sections[i].sname)+1;

		strts+=strlen(source->sections[i].sname)+1;	
	}
	uint8_t*out=malloc(total_size);
	if(!out) {LOG_ERROR("couldn't malloc return buffer"); LOG_DEBUG("returning NULL"); return NULL;}
	(*ressize)=total_size;
	memcpy(out, source->header, GM_HEADER_SIZE);
	size_t*codelen=(void*)(out+16);
	(*codelen)=total_size-GM_HEADER_SIZE;
	uint8_t*printptr=out+GM_HEADER_SIZE;
	gm_sectable_header sechead=
	{
		.seccounter=source->seccount,
		.sectable_offset=GM_HEADER_SIZE+sizeof(gm_sectable_header),
		.strtable_offset=GM_HEADER_SIZE
								+sizeof(gm_sectable_header)
								+sizeof(gm_sectable_entry)*(source->seccount),
		.strtable_size=strts
	};
	memcpy(printptr, &sechead, sizeof(gm_sectable_header));
	printptr+=sizeof(gm_sectable_header);
	size_t codeoff=sechead.strtable_offset+sechead.strtable_size;
	for(size_t i=0; i<source->seccount; i++)
	{
		gm_sectable_entry thisentry=
		{
			.stype=source->sections[i].stype,
			.sflags=source->sections[i].sflags,
			.length=gmld_section_length(&(source->sections[i])),
			.entries=source->sections[i].entries_count,
			.offset=codeoff
		};
		codeoff+=thisentry.length;

		memcpy(printptr, &thisentry, sizeof(gm_sectable_entry));
		printptr+=sizeof(gm_sectable_entry);
	}
	for(size_t i=0; i<source->seccount; i++)
	{
		memcpy(printptr, source->sections[i].sname, strlen(source->sections[i].sname)+1);
		printptr+=strlen(source->sections[i].sname)+1;
	}
	for(size_t i=0; i<source->seccount; i++)
	{
		switch(source->sections[i].stype)
		{
			case(GMLD_SYMTAB):
			case(GMLD_RELOCTAB):
				{
					size_t blen;
					uint8_t*raw=gmld_make_raw(&(source->sections[i]), &blen);
					if(!raw)
					{
						free(out); return NULL;
					}
					memcpy(printptr, raw, blen);
					free(raw);
					printptr+=blen;
					break;
				}
			default:
				{
					memcpy(printptr, source->sections[i].data.raw, source->sections[i].length); //temporarily copying raw
					printptr+=source->sections[i].length;
				}
		}
	}
	return out;
}

bool gmld_add_section(GmFile*target, const GmSection*section)
{
	GmSection*replacement=malloc(sizeof(GmSection)*(target->seccount+1));
	if(!replacement) {
		LOG_ERROR("replacement section array malloc failed");
		LOG_DEBUG("returned false");
		return false;
	}
	memcpy(replacement, target->sections, sizeof(GmSection)*(target->seccount));
	replacement[target->seccount]=(GmSection)(*section);
	replacement[target->seccount].infile_index=target->seccount;
	for(size_t i=0; i<target->seccount+1; i++)
	{
		switch(replacement[i].stype)
		{
			case(GMLD_SYMTAB):
			{
				if(replacement[i].length)
				{
					LOG_ERROR("can not modify unparsed symtab section, this operation will result in inconsistencies");
					LOG_DEBUG("when processing symtab \"%s\"", replacement[i].sname);
					continue;
				}
				for(size_t i1=0; i1<replacement[i].entries_count; i1++)
					replacement[i].data.symbols[i1].target=
						replacement+(replacement[i].data.symbols[i1].target->infile_index);
				break;
			}
			case(GMLD_RELOCTAB):
			{
				if(replacement[i].length)
				{
					LOG_ERROR("can not modify unparsed reloctab section, this operation will result in inconsistencies");
					LOG_DEBUG("when processing reloctab \"%s\"", replacement[i].sname);
					continue;
				}
				for(size_t i1=0; i1<replacement[i].entries_count; i1++)
					replacement[i].data.relocations[i1].target=
						replacement+(replacement[i].data.relocations[i1].target->infile_index);
				break;
			}
			default: continue;
		}
	}
	free(target->sections);
	target->seccount++;
	target->sections=replacement;
	return true;
}

// 0 1 2 3 4 5 6 7 8 9
//       ^
//seccount=10, id=3
// 0 1 2 4 5 6 7 8 9
// 0 1 2 3 4 5 6 7 8


bool gmld_strip_section(GmFile*target, size_t id)
{
	if(id>=target->seccount) { LOG_ERROR("id is OOB"); LOG_DEBUG("%zu > %zu", id, target->seccount); return false;}
	GmSection*replacement=malloc(sizeof(GmSection)*(target->seccount-1));
	if(!replacement) {
		LOG_ERROR("replacement section array malloc failed");
		//LOG_INFO("returned false");
		return false;
	}
	memcpy(replacement, target->sections, sizeof(GmSection)*id);
	memcpy(replacement+id, target->sections+id+1, sizeof(GmSection)*(target->seccount-id-1));
	for(size_t i=0; i<target->seccount-1; i++)
	{
		switch(replacement[i].stype)
		{
			case(GMLD_SYMTAB):
			{
				if(replacement[i].length)
				{
					LOG_ERROR("can not modify unparsed symtab section, this operation will result in inconsistencies");
					LOG_DEBUG("when processing symtab \"%s\"", replacement[i].sname);
					continue;
				}
				for(size_t i1=0; i1<replacement[i].entries_count; i1++)
				{
					if(replacement[i].data.symbols[i1].target->infile_index==id)
					{
						LOG_ERROR("trying to delete a section with dependencies");
						LOG_WARNING("symbol \"%s\" in section \"%s\" refers to section being removed (%s)", replacement[i].data.symbols[i1].name, replacement[i].sname, target->sections[id].sname);
						free(replacement);
						return false;
					}
					if(replacement[i].data.symbols[i1].target->infile_index>id)
						replacement[i].data.symbols[i1].target=
							replacement+(replacement[i].data.symbols[i1].target->infile_index-1);
					else
						replacement[i].data.symbols[i1].target=
							replacement+(replacement[i].data.symbols[i1].target->infile_index);
				}
				break;
			}
			case(GMLD_RELOCTAB):
			{
				if(replacement[i].length)
				{
					LOG_ERROR("can not modify unparsed reloctab section, this operation will result in inconsistencies");
					LOG_DEBUG("when processing reloctab \"%s\"", replacement[i].sname);
					continue;
				}
				for(size_t i1=0; i1<replacement[i].entries_count; i1++)
				{
					if(replacement[i].data.relocations[i1].target->infile_index==id)
					{
						LOG_ERROR("trying to delete a section with dependencies");
						LOG_WARNING("relocation for \"%s\" in section \"%s\" targets section being removed (%s)", replacement[i].data.relocations[i1].requested_symbol, replacement[i].sname, target->sections[id].sname);
						free(replacement);
						return false;
					}
					if(replacement[i].data.relocations[i1].target->infile_index>id)
						replacement[i].data.relocations[i1].target=
							replacement+(replacement[i].data.relocations[i1].target->infile_index-1);
					else
						replacement[i].data.relocations[i1].target=
							replacement+(replacement[i].data.relocations[i1].target->infile_index);
				}
				break;
			}
			default: continue;
		}
	}
	GmSection*tsec=target->sections+id;
	switch(tsec->stype)
	{
		case(GMLD_SYMTAB):
		{
			if(tsec->length) break;
			for(size_t i=0; i<tsec->entries_count; i++)
				free(tsec->data.symbols[i].name);
			free(tsec->data.symbols);
			break;
		}
		case(GMLD_RELOCTAB):
		{
			if(tsec->length) break;
			for(size_t i=0; i<tsec->entries_count; i++)
				free(tsec->data.relocations[i].requested_symbol);
			free(tsec->data.relocations);
			break;
		}
		default: break;
	}
	free(tsec->sname);
	for(size_t i=id; i<target->seccount-1; i++)
		replacement[i].infile_index--;
	free(target->sections);
	target->sections=replacement;
	target->seccount--;
	return true;
}

bool gmld_strip_section_by_name(GmFile*target, const char*name)
{
	for(size_t i=0; i<target->seccount; i++)
		if(!strcmp(target->sections[i].sname, name))
		{
			return gmld_strip_section(target, i);
		}
	LOG_ERROR("no section \"%s\" found", name);
	return false;
}

bool gmld_mark_symbol(GmSection*symtab, const GmSection*target, const GmSymbol*symbol)
{
	if(!(symtab->stype==GMLD_SYMTAB)) 
	{
		LOG_ERROR("wrong section type to record a symbol into");
		return false;
	}
	if(symtab->length) 
	{
		LOG_ERROR("can not modify unparsed symtab");
		return false;
	}
	GmSymbol*rl=malloc(sizeof(GmSymbol)*(symtab->entries_count+1));
	if(!rl)
	{
		LOG_ERROR("couldn't relocate symtab section buffer");
		return false;
	}
	memcpy(rl, symtab->data.symbols, sizeof(GmSymbol)*(symtab->entries_count));
	rl[symtab->entries_count]=(GmSymbol)(*symbol);
	rl[symtab->entries_count].target=target;
	free(symtab->data.symbols);
	symtab->data.symbols=rl;
	symtab->entries_count++;
	return true;
}

bool gmld_mark_relocation(GmSection * reloctab, const GmSection* target, const GmRelocation*reloc)
{
	if(!(reloctab->stype==GMLD_RELOCTAB)) 
	{
		LOG_ERROR("wrong section type to record a relocation record into");
		return false;
	}
	if(reloctab->length)
	{
		LOG_ERROR("can not process unparsed reloctab");
		return false;
	}
	GmRelocation*rl=malloc(sizeof(GmRelocation)*(reloctab->entries_count+1));
	if(!rl)
	{
		LOG_ERROR("couldn't relocate symtab section buffer");
		return false;
	}
	memcpy(rl,reloctab->data.relocations, sizeof(GmRelocation)*(reloctab->entries_count));
	rl[reloctab->entries_count]=(GmRelocation)(*reloc);
	rl[reloctab->entries_count].target=target;
	free(reloctab->data.relocations);
	reloctab->data.relocations=rl;
	reloctab->entries_count++;
	return true;
}

bool gmld_unmark_symbol(GmSection*symtab, size_t id)
{
	if(symtab->stype!=GMLD_SYMTAB)
	{
		LOG_ERROR("wrong section type");
		return false;
	}
	if(symtab->length)
	{
		LOG_ERROR("processing unparsed symtab section");
		LOG_DEBUG("section \"%s\"", symtab->sname);
		return false;
	}
	if(id>=symtab->entries_count)
	{
		LOG_ERROR("id is OOB");
		LOG_DEBUG("%zu >= %zu", id, symtab->entries_count);
		return false;
	}
	GmSymbol*replacement=malloc(sizeof(GmSymbol)*(symtab->entries_count-1));
	memcpy(replacement, symtab->data.symbols, sizeof(GmSymbol)*id);
	memcpy(replacement+id, symtab->data.symbols+id+1, sizeof(GmSymbol)*(symtab->entries_count-id-1));
	free(symtab->data.symbols[id].name);
	free(symtab->data.symbols);
	symtab->data.symbols=replacement;
	symtab->entries_count--;
	return true;
}

bool gmld_unmark_relocation(GmSection*reloctab, size_t id)
{
	if(reloctab->stype!=GMLD_RELOCTAB)
	{
		LOG_ERROR("wrong section type");
		return false;
	}
	if(reloctab->length)
	{
		LOG_ERROR("processing unparsed reloctab section");
		LOG_DEBUG("section \"%s\"", reloctab->sname);
		return false;
	}
	if(id>=reloctab->entries_count)
	{
		LOG_ERROR("id is OOB");
		LOG_DEBUG("%zu >= %zu", id, reloctab->entries_count);
		return false;
	}
	GmRelocation*replacement=malloc(sizeof(GmRelocation)*(reloctab->entries_count-1));
	memcpy(replacement, reloctab->data.relocations, sizeof(GmRelocation)*id);
	memcpy(replacement+id, reloctab->data.relocations+id+1, sizeof(GmRelocation)*(reloctab->entries_count-id-1));
	free(reloctab->data.relocations[id].requested_symbol);
	free(reloctab->data.relocations);
	reloctab->data.relocations=replacement;
	reloctab->entries_count--;
	return true;
}

bool gmld_unmark_symbol_by_name(GmSection*symtab, const char*tname)
{
	if(symtab->stype!=GMLD_SYMTAB)
	{
		LOG_ERROR("wrong section type");
		return false;
	}
	if(symtab->length)
	{
		LOG_ERROR("processing unparsed symtab section");
		LOG_DEBUG("section \"%s\"", symtab->sname);
		return false;
	}
	for(size_t i=0; i<symtab->entries_count; i++)
		if(!strcmp(symtab->data.symbols[i].name, tname))
			return gmld_unmark_symbol(symtab, i);
	LOG_ERROR("no symbol present under given name");
	LOG_DEBUG("\"%s\" not found in \"%s\"", tname, symtab->sname);
	return false;
}

void gmld_dealloc_gmfile(GmFile*target)
{
	for(size_t i=0; i<target->seccount; i++)
	{
		GmSection*sc=target->sections+i;
		switch(target->sections[i].stype)
		{
			case(GMLD_SYMTAB):
			{
				if(target->sections[i].length) break; //failsafe for unparsed sections
				for(size_t ii=0; ii<sc->entries_count; ii++)
					free(sc->data.symbols[ii].name);
				free(sc->data.symbols);
				break;
			}
			case(GMLD_RELOCTAB):
			{
				if(target->sections[i].length) break;
				for(size_t ii=0; ii<sc->entries_count; ii++)
					free(sc->data.relocations[ii].requested_symbol);
				free(sc->data.relocations);
				break;
			}
			default: break;
		}
		free(sc->sname);
	}
	free(target->sections);
	return; //
}

bool gmld_relocate(GmRelocation*reloc, const GmSymbol*source)
{
	switch(reloc->target->stype)
	{
		case(GMLD_RELOCTAB):
		case(GMLD_SYMTAB):
		{
			if(reloc->target->length) break; //ok-ish
			LOG_ERROR("relocating inside table-type section");
			LOG_DEBUG("section \"%s\"", reloc->target->sname);
			return false;
		}
		default: break;
	}
	if(!source->stype)
	{
		LOG_ERROR("can not relocate with an undefined symbol");
		LOG_DEBUG("relocating for symbol \"%s\" - undefined", source->name);
		return false;
	}
	if(strcmp(reloc->requested_symbol, source->name))
	{
		LOG_ERROR("invalid relocation requested");
		LOG_DEBUG("\"%s\" requested, got \"%s\"", reloc->requested_symbol, source->name);
		return false;
	}
	uint8_t*tbuffer=NULL;
	size_t tbl=0;
	switch(source->target->stype)
	{
		case(GMLD_RELOCTAB):
		case(GMLD_SYMTAB):
		{
			LOG_WARNING("symbol refers to a table-type seciton \"%s\" that may change after relocations", source->target->sname);
			if(!source->ssem) //function relocation
				LOG_ERROR("table-like section can not contain function text");
			LOG_DEBUG("instantiating current version into byte-sequence");
			if(!(tbuffer=gmld_make_raw(source->target, &tbl)))
			{
				LOG_ERROR("could not instantiate");
				return false;
			}
			//relocating in a raw-byte section
			uint8_t*pptr=reloc->target->data.raw+reloc->offset, *rptr=tbuffer+source->offset;
			for(size_t i=0; i<source->size; i++)
			{
				if(rptr-tbuffer>=tbl)
				{
					LOG_ERROR("went OOB after instantiating");
					LOG_DEBUG("read %zu bytes from temporary buffer", i);
					LOG_WARNING("relocation area has been altered!");
					free(tbuffer);
					return false;
				}
				if(pptr-reloc->target->data.raw>=reloc->target->length)
				{
					LOG_ERROR("went OOB in relocation area");
					LOG_DEBUG("%zu bytes inside \"%s\", %zu bytes relocated", pptr-reloc->target->data.raw, reloc->target->sname, i);
					LOG_WARNING("relocation area has been altered!");
					free(tbuffer);
					return false;
				}
				(*pptr)=(*rptr);
				pptr++;
				rptr++;
			}
			free(tbuffer);
			return true;
		}
		default:
		{
			if(source->ssem) //relocating data
			{
				uint8_t*pptr=reloc->target->data.raw+reloc->offset, *rptr=source->target->data.raw+source->offset;
				for(size_t i=0; i<source->size; i++)
				{
					if(rptr-source->target->data.raw>=source->target->length)
					{
						LOG_ERROR("went OOB when reading symbol data bytes");
						LOG_DEBUG("%zu bytes inside \"%s\", %zu bytes relocated", rptr-source->target->data.raw, source->target->sname, i);
						LOG_WARNING("relocation area has been altered!");
						return false;
					}
					if(pptr-reloc->target->data.raw>=reloc->target->length)
					{
						LOG_ERROR("went OOB in relocation area");
						LOG_DEBUG("%zu bytes inside \"%s\", %zu bytes relocated", pptr-reloc->target->data.raw, reloc->target->sname, i);
						LOG_WARNING("relocation area has been altered!");
						return false;
					}
					(*pptr)=(*rptr);
					pptr++;
					rptr++;
				}
			}else
			{
				uint64_t faddr=source->offset;
				memcpy((uint16_t*)&faddr+3, &(source->target->infile_index), sizeof(uint16_t)); //unholy
				uint8_t*pptr=reloc->target->data.raw+reloc->offset, *rptr=(void*)&faddr;
				for(size_t i=0; i<sizeof(uint64_t); i++)
				{
					if(pptr-reloc->target->data.raw>=reloc->target->length)
					{
						LOG_ERROR("went OOB in relocation area");
						LOG_DEBUG("%zu bytes inside \"%s\", %zu/8 bytes relocated", pptr-reloc->target->data.raw, reloc->target->sname, i);
						LOG_WARNING("relocation area has been altered!");
						return false;
					}
					(*pptr)=(*rptr);
					pptr++;
					rptr++;
				}
			}
			return true;
		}
	}
}

GmSection*gmld_find_section(GmFile*file, const char*name)
{
	for(size_t i=0; i<file->seccount; i++)
		if(!strcmp(file->sections[i].sname, name))
			return file->sections+i;
	return NULL;
}

///MAIN FUNCTIONS///

bool gmld_resolve_from_self(GmFile*file)
{ //O(n^2), like really shitty
//  could be made better with a prefix tree
	GmSection*resolved_notes, resnotes_new;
	bool add_resnotes=false;
	if(!(resolved_notes=gmld_find_section(file, GMLD_RELRECORDS_NAME)))
	{
		resnotes_new=(GmSection)
		{
			.stype=GMLD_RELOCTAB,
			.sflags=GMLD_INTERNAL,
			.length=0,
			.entries_count=0,
			.data.relocations=NULL,
			.sname=strmkdyn(GMLD_RELRECORDS_NAME)
		};
		resolved_notes=&resnotes_new;
		add_resnotes=true;
	}
	if(add_resnotes) //empty so far
	{
		if(!gmld_add_section(file, resolved_notes))
		{
			LOG_ERROR("could not add notes section when required");
			//LOG_INFO("all other changes to the file have been done correctly");
			return false;
		}
		resolved_notes=file->sections+(file->seccount-1);
	}
	GmSection*current_reloctab,*current_symtab,*first_symtab,*first_reloctab;
	first_symtab=file->sections;
	for(; first_symtab-file->sections<file->seccount; ++first_symtab)
		if(first_symtab->stype==GMLD_SYMTAB)
			break;
	if(first_symtab-file->sections >= file->seccount)
	{
		LOG_DEBUG("no symbols in file, skipping");
		return true;
	}
	first_reloctab=file->sections;
	for(; first_reloctab-file->sections<file->seccount; ++first_reloctab)
		if(first_reloctab->stype==GMLD_RELOCTAB)
			if(strcmp(GMLD_RELRECORDS_NAME, first_reloctab->sname))
				break;
	if(first_reloctab-file->sections >= file->seccount)
	{
		LOG_DEBUG("no relocations in file, skipping");
		return true;
	}
	LOG_DEBUG("first reloctab at \"%s\"", first_reloctab->sname);
	LOG_DEBUG("first symtab at \"%s\"", first_symtab->sname);

	for(current_reloctab=first_reloctab; //iterate over all sections after first_reloctab
		current_reloctab-file->sections < file->seccount;
		++current_reloctab)
		if(current_reloctab->stype==GMLD_RELOCTAB)
			//if(strcmp(GMLD_RELRECORDS_NAME, current_reloctab->sname)) //not the special section
			if(!(current_reloctab->sflags&GMLD_INTERNAL)) //better way for checking
			{
				LOG_DEBUG("processing \"%s\"", current_reloctab->sname);
				if(current_reloctab->length) { LOG_DEBUG("skipping unparsed reloctab"); continue;}
				//found proper reloctab
				GmSymbol*last_guess=NULL;
				for(GmRelocation*rel=current_reloctab->data.relocations; //iterate over all relocations
					rel-current_reloctab->data.relocations < current_reloctab->entries_count;
					++rel)
				{
					//try shortcut first
					LOG_DEBUG("looking for \"%s\"", rel->requested_symbol);
					bool did_shortcut=false, did_relocate=false;
					if(last_guess)
					{
						if((!strcmp(last_guess->name, rel->requested_symbol))&&(last_guess->ssem==rel->reqs)) //relocation asks for the same symbol
						{
							if(!gmld_relocate(rel, last_guess))
							{
								LOG_ERROR("validated relocation failed");
								LOG_DEBUG("relocating \"%s\" into"
										" \"%s\" from \"%s\"",
										last_guess->name,
										rel->target->sname,
										last_guess->target->sname);
								LOG_WARNING("some relocations have been done");
								return false;
							}
							if(!last_guess->ssem) //just relocated a function
							{
								GmRelocation tmp=*rel; //mark resolved function relocation
								tmp.requested_symbol=strmkdyn(rel->requested_symbol);
								if(!gmld_mark_relocation(resolved_notes, rel->target, &tmp))
								{
									LOG_ERROR("couldn't mark resolved relocation");
									LOG_DEBUG("after relocating \"%s\" into \"%s\"",
											rel->requested_symbol,
											rel->target->sname);
									LOG_WARNING("some relocations have been done");
									free(tmp.requested_symbol);
									return false;
								}
							}
							LOG_DEBUG("shortcutting \"%s\" succeeded", last_guess->name);
							did_shortcut=true;
							did_relocate=true;
						}else
							last_guess=NULL;
					}
					if(!did_shortcut)
						//for(current_symtab=first_symtab; //iterate over all symtabs //UB UB UB UB UB 
						for(current_symtab=file->sections;
							current_symtab-file->sections < file->seccount;
							++current_symtab)
							if(current_symtab->stype==GMLD_SYMTAB)
							{
								if(current_symtab->length) { LOG_DEBUG("skipping unparsed symtab"); continue; }
								//found proper symtab
								for(GmSymbol*sym=current_symtab->data.symbols; //look for a matching symbol
									sym-current_symtab->data.symbols < current_symtab->entries_count;
									++sym)
									if((!strcmp(sym->name, rel->requested_symbol))&&(sym->ssem==rel->reqs)&&(sym->stype))
									{
									//matches names, semantics and isn't undefined
										if(!gmld_relocate(rel, sym)) 
										{ 
											LOG_ERROR("validated relocation failed");
											LOG_DEBUG("relocating \"%s\" into"
												" \"%s\" from \"%s\"",
												sym->name,
												rel->target->sname,
												sym->target->sname);
											LOG_WARNING("some relocations have been done");
											return false;
										}
										did_relocate=true;
										if(!sym->ssem) //just relocated a function
										{
											GmRelocation tmp=*rel; //mark resolved function relocation
											tmp.requested_symbol=strmkdyn(rel->requested_symbol);
											if(!gmld_mark_relocation(resolved_notes, rel->target, &tmp))
											{
												LOG_ERROR("couldn't mark resolved relocation");
												LOG_DEBUG("after relocating \"%s\" into \"%s\"",
														rel->requested_symbol,
														rel->target->sname);
												LOG_WARNING("some relocations have been done");
												free(tmp.requested_symbol);
												return false;
											}
										}
										last_guess=sym;
										current_symtab=file->sections+file->seccount;
										break;
									}
							}
					if(did_relocate)
					{
						size_t id=rel-current_reloctab->data.relocations;
						LOG_DEBUG("done processing relocation in \"%s\" under #%zu",
								current_reloctab->sname,
								rel-current_reloctab->data.relocations);
						if(!gmld_unmark_relocation(current_reloctab, id))
						{
							LOG_ERROR("could not unmark processed relocation");
							LOG_WARNING("this is likely to be unrecoverable");
							return false;
						}
						//0 1 2 3 4 5
						//    ^
						//0 1 3 4 5
						//    ^
						rel=current_reloctab->data.relocations+id; //restore pointer
						rel--; //because at the end of cycle it's going to jump forward automatically
						//	    (at the end of iteration it should point to one before next)
					}else
					{
						LOG_DEBUG("did not find \"%s\"", rel->requested_symbol);
					}
				} //done iterating through all relocations in current_reloctab
			}
	//done doing relocations
	for(current_reloctab=first_reloctab; 
		current_reloctab-file->sections < file->seccount;
		++current_reloctab)
		if(current_reloctab->stype==GMLD_RELOCTAB)
			if((!(current_reloctab->sflags&GMLD_INTERNAL))&&(!current_reloctab->entries_count)) //empty valid reloctab
			{
				LOG_DEBUG("removing resolved (%zu relocations left) reloctab \"%s\"", current_reloctab->entries_count, current_reloctab->sname);
				size_t id=current_reloctab->infile_index;
				if(!gmld_strip_section(file, current_reloctab->infile_index))
				{
					LOG_ERROR("could not remove resolved reloctab section");
					LOG_DEBUG("attempting to remove \"%s\"", current_reloctab->sname);
					return false;
				}
				current_reloctab=file->sections+id; //pick up from the next section
				current_reloctab--; //analogous to rel
			}
	LOG_DEBUG("going for a final index cleanup pass over resolved");
	LOG_DEBUG("section indices might have changed after empty reloctab removals");
	GmSymbol*last_guess=NULL;
	current_reloctab=gmld_find_section(file, GMLD_RELRECORDS_NAME);
	if(!current_reloctab)
	{
		LOG_ERROR("couldn't find relocation records (just added btw)");
		return false;
	}
	for(GmRelocation*rel=current_reloctab->data.relocations; //iterate over all relocations
		rel-current_reloctab->data.relocations < current_reloctab->entries_count;
		++rel)
	{
		//try shortcut first
		LOG_DEBUG("looking for \"%s\"", rel->requested_symbol);
		bool did_shortcut=false, did_relocate=false;
		if(last_guess)
		{
			if((!strcmp(last_guess->name, rel->requested_symbol))&&(last_guess->ssem==rel->reqs)) //relocation asks for the same symbol
			{
				if(!gmld_relocate(rel, last_guess))
				{
					LOG_ERROR("validated relocation failed");
					LOG_DEBUG("relocating \"%s\" into"
							" \"%s\" from \"%s\"",
							last_guess->name,
							rel->target->sname,
							last_guess->target->sname);
					LOG_WARNING("some relocations have been done");
					return false;
				}
				LOG_DEBUG("shortcutting \"%s\" succeeded", last_guess->name);
				did_shortcut=true;
				did_relocate=true;
			}else
				last_guess=NULL;
		}
		if(!did_shortcut)
		{
			LOG_DEBUG("shortcut failed");
			for(current_symtab=file->sections; //iterate over all symtabs
				current_symtab-file->sections < file->seccount;
				++current_symtab)
				if(current_symtab->stype==GMLD_SYMTAB)
				{
					LOG_DEBUG("checking in \"%s\"", current_symtab->sname);
					if(current_symtab->length) { LOG_DEBUG("skipping unparsed symtab"); continue; }
					//found proper symtab
					for(GmSymbol*sym=current_symtab->data.symbols; //look for a matching symbol
						sym-current_symtab->data.symbols < current_symtab->entries_count;
						++sym)
						if((!strcmp(sym->name, rel->requested_symbol))&&(sym->ssem==rel->reqs)&&(sym->stype))
						{
						//matches names, semantics and isn't undefined
							LOG_DEBUG("found \"%s\" in \"%s\"", sym->name, current_symtab->sname);
							if(!gmld_relocate(rel, sym)) 
							{ 
								LOG_ERROR("validated relocation failed");
								LOG_DEBUG("relocating \"%s\" into"
									" \"%s\" from \"%s\"",
									sym->name,
									rel->target->sname,
									sym->target->sname);
								LOG_WARNING("some relocations have been done");
								return false;
							}
							did_relocate=true;
							last_guess=sym;
							current_symtab=file->sections+file->seccount;
							break;
						}
				}
		}
		if(did_relocate)
			LOG_DEBUG("\"%s\" relocated successfully", rel->requested_symbol);
		else
			LOG_DEBUG("\"%s\" was not found (should've been given it's in relocation records)", rel->requested_symbol);
	} //done iterating through all relocations in current_reloctab
	return true;
}

bool gmld_resolve_merge(GmFile*file1, GmFile*file2, GmFile*result)
{
	GmFile ret;
	GmSection copy;
	memcpy(ret.header, file1->header, GM_HEADER_SIZE);
	ret.seccount=file1->seccount;
	ret.sections=malloc(sizeof(GmSection)*ret.seccount);
	for(GmSection*iter=file1->sections;
		iter-file1->sections < file1->seccount;
		++iter)
	{
		copy=*iter;
		copy.sname=strmkdyn(iter->sname);
		switch(copy.stype)
		{
			case(GMLD_SYMTAB):
			{
				if(copy.length) break;
				copy.data.symbols=malloc(sizeof(GmSymbol)*copy.entries_count);
				if(!copy.data.symbols)
				{
					LOG_ERROR("could not allocate copy buffer");
					LOG_DEBUG("for section \"%s\"", copy.sname);
					LOG_WARNING("this is very likely unrecoverable");
					return false;
				}
				memcpy(copy.data.symbols, iter->data.symbols, sizeof(GmSymbol)*copy.entries_count); //symbols target the array in file1
				for(size_t i=0; i<copy.entries_count; i++)
					copy.data.symbols[i].name=strmkdyn(copy.data.symbols[i].name);
				break;
			}
			case(GMLD_RELOCTAB):
			{
				if(copy.length) break;
				copy.data.relocations=malloc(sizeof(GmRelocation)*copy.entries_count);
				if(!copy.data.relocations)
				{
					LOG_ERROR("could not allocate copy buffer");
					LOG_DEBUG("for section \"%s\"", copy.sname);
					LOG_WARNING("this is very likely unrecoverable");
					return false;
				}
				memcpy(copy.data.relocations, iter->data.relocations, sizeof(GmRelocation)*copy.entries_count);
				for(size_t i=0; i<copy.entries_count; i++)
					copy.data.relocations[i].requested_symbol=strmkdyn(copy.data.relocations[i].requested_symbol);
				break;
			}
			default: break;
		}
		ret.sections[iter-file1->sections]=copy;
	}
	copy=(GmSection) //turn into a bogus
	{
		.stype=GMLD_TEXT,
		.length=0,
		.entries_count=0,
		.data.raw=NULL,
		.sname=NULL
	};
	if(!gmld_add_section(&ret, &copy))
	{
		LOG_ERROR("could not add bogus section");
		return false;
	}
	if(!gmld_strip_section(&ret, ret.seccount-1))
	{
		LOG_ERROR("could not remove bogus section");
		return false;
	}//at this point ret contains a copy of file1
	GmSection*resolved_file_2;
	for(GmSection*iter=file2->sections;
		iter-file2->sections < file2->seccount;
		++iter) //pre mark empty sections
	{
		copy=*iter;
		copy.sname=strmkdyn(iter->sname);
		switch(copy.stype)
		{
			case(GMLD_SYMTAB):
			case(GMLD_RELOCTAB):
			{
				if(copy.length) break;
				copy.entries_count=0;
				copy.data.raw=NULL;
				break;
			}
			default: break;
		}
		if(!gmld_add_section(&ret, &copy))
		{
			LOG_ERROR("could not append empty section");
			LOG_DEBUG("processing empty copy of \"%s\"", copy.sname);
			LOG_WARNING("this isn't recoverable");
			return false;
		}
	}
	for(GmSection*iter=file2->sections;
		iter-file2->sections < file2->seccount;
		++iter) //correctly mark all symbols and relocations
	{
		LOG_DEBUG("attempting to fill \"%s\"", iter->sname);
		switch(iter->stype)
		{
			case(GMLD_SYMTAB):
			{
				if(iter->length) break;
				for(GmSymbol* siter=iter->data.symbols;
					siter-iter->data.symbols < iter->entries_count;
					++siter)
				{
					LOG_DEBUG("appending \"%s\"", siter->name);
					GmSymbol ecopy=(*siter);
					ecopy.name=strmkdyn(siter->name);
					if(!gmld_mark_symbol(ret.sections+file1->seccount+iter->infile_index,
						ret.sections+file1->seccount+siter->target->infile_index,
						&ecopy))
					{
						LOG_ERROR("couldn't mark new symbol");
						LOG_DEBUG("while processing \"%s\"", siter->name);
						return false;
					}
				}
				break;
			}
			case(GMLD_RELOCTAB):
			{
				if(iter->length) break;
				if(iter->sflags&GMLD_INTERNAL) //is a relocation record
					resolved_file_2=iter;
				for(GmRelocation* siter=iter->data.relocations;
					siter-iter->data.relocations < iter->entries_count;
					++siter)
				{
					LOG_DEBUG("appending \"%s\"", siter->requested_symbol);
					GmRelocation ecopy=(*siter);
					ecopy.requested_symbol=strmkdyn(siter->requested_symbol);
					if(!gmld_mark_relocation(ret.sections+file1->seccount+iter->infile_index,
						ret.sections+file1->seccount+siter->target->infile_index,
						&ecopy))
					{
						LOG_ERROR("couldn't mark new symbol");
						LOG_DEBUG("while processing \"%s\"", siter->requested_symbol);
						return false;
					}
				}
				break;
			}
			default:break;
		}
	}//at this point ret contanins file1+file2
	resolved_file_2=ret.sections+file1->seccount+resolved_file_2->infile_index;
	free(resolved_file_2->sname);
	resolved_file_2->sname=strmkdyn(GMLD_RELRECORDS_NAME".expired");
	resolved_file_2->sflags=resolved_file_2->sflags&(~GMLD_INTERNAL);
	for(GmSection*iter=ret.sections;
		iter-ret.sections < ret.seccount; //remove all local symbols
		++iter) 
	 	if(iter->stype==GMLD_SYMTAB)
		{
			if(iter->length) continue;
			for(GmSymbol* siter=iter->data.symbols;
				siter-iter->data.symbols < iter->entries_count;
				++siter)
				if(siter->stype==GMLD_LOCAL)
				{
					size_t id=siter-iter->data.symbols;
					if(!gmld_unmark_symbol(iter, id))
					{
						LOG_ERROR("couldn't unmark local symbol");
						LOG_DEBUG("when unmarking \"%s\" in \"%s\"", siter->name, iter->sname);
						return false;
					}
					siter=iter->data.symbols+id-1;
				}
		}
	if(!gmld_resolve_from_self(&ret))
	{
		LOG_ERROR("could not resolve concatenated file");
		return false;
	}
	(*result)=ret;
	return true;
}
