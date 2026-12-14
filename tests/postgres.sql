-- CI only, isolated PostgreSQL with stand-in Supabase roles and schemas.
create extension if not exists pgcrypto;
create role anon;
create role authenticated;
create role service_role bypassrls;
create schema auth;
create table auth.users(id uuid primary key);
create schema storage;
create table storage.buckets(id text primary key,name text,public boolean);
\ir ../supabase/migrations/001_store.sql
do $$
declare a uuid:=gen_random_uuid(); b uuid:=gen_random_uuid(); o uuid:=gen_random_uuid(); k text;
begin
insert into auth.users values(a),(b);
insert into customers(id) values(a),(b);
insert into orders(id,owner,items,currency,session) values(o,a,array['curvy'],'eur','session');
perform fulfill('event',o,'session','pi',3900,'eur',null,null);
perform fulfill('event',o,'session','pi',3900,'eur',null,null);
perform fulfill('event2',o,'session','pi',3900,'eur',null,null);
select token into strict k from licenses where owner=a;
assert not exists(select from licenses where owner=b);
assert not has_table_privilege('authenticated','orders','SELECT');
assert not has_table_privilege('anon','licenses','SELECT');
assert not has_function_privilege('authenticated','fulfill(text,uuid,text,text,integer,text,text,text)','EXECUTE');
begin
 perform authorize_device(b,k,'curvy','1','activate');
 raise exception 'cross customer activation';
exception when no_data_found then null;
end;
perform authorize_device(a,k,'curvy','1','activate');
perform authorize_device(a,k,'curvy','1','activate');
perform authorize_device(a,k,'curvy','2','activate');
assert (select count(*) from activations)=2;
perform refund('pi',3900);
assert (select revoked from licenses where token=k);
end $$;
