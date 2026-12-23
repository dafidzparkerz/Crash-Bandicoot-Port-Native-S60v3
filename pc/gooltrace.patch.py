# temp: trace every instruction of objects of type TT from picture TF for TN pictures
f='build/gsrc/gool.c';t=open(f).read()
a='    instruction = *(obj->pc++);\n'
assert t.count(a)==1
t=t.replace(a,a+'''    { extern int g_pics; extern char *getenv(const char*); extern int printf(const char*,...); if (getenv("TF") && g_pics >= atoi(getenv("TF")) && g_pics < atoi(getenv("TF")) + atoi(getenv("TN"))) { gool_header *h_ = (gool_header*)obj->global->items[0]; if ((int)h_->type >> 0 == atoi(getenv("TT"))) printf("T %d s%d st%d pc %d op %02x a %03x b %03x sp-1 %x\\n", g_pics, obj->subtype, obj->state, (int)(obj->pc - 1 - (uint32_t*)obj->global->items[1]), instruction >> 24, (instruction >> 12) & 0xfff, instruction & 0xfff, obj->sp[-1]); } }
''')
open(f,'w').write(t)
t=open(f).read()
a="  is_main = entity->group == 3"
t=t.replace(a,'  { extern int g_pics; extern char *getenv(const char*); extern int printf(const char*,...); if (getenv("SP") && !(spawns[entity->id] & 1)) printf("spawn: picture %d zone type %d ent %d type %d sub %d id %d group %d spawnbits %x main %p loc %d %d %d flags %d %d %d\\n", g_pics, zone->type, entity_idx, entity->type, entity->subtype, entity->id, entity->group, spawns[entity->id], main_obj, entity->loc.x, entity->loc.y, entity->loc.z, entity->init_flags_a, entity->init_flags_b, entity->init_flags_c); }\n'+a)
open(f,'w').write(t)
