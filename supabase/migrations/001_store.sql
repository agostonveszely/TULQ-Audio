begin;
create table products(id text primary key check(id ~ '^[a-z0-9-]+$'),name text not null, category text not null,description text not null, eur int check(eur>=50),usd int check(usd>=50),sale_eur int check(sale_eur>=50),sale_usd int check(sale_usd>=50), members text[] default '{}', image text check(image like 'https://%' or image='/curvy.jpg'),manual text check(manual like 'https://%'),features jsonb not null default '{}',spec text,installation text,visible boolean default false,enabled boolean default false,trial_days int default 0 check(trial_days between 0 and 90),devices int default 2 check(devices between 1 and 100));
create table pages(id text primary key,body text not null);
create table demos(id uuid primary key default gen_random_uuid(), product text references products not null,title text not null,dry text not null check(dry like 'https://%'),wet text not null check(wet like 'https://%'),dry_lufs real not null,wet_lufs real not null,published boolean default false);
create table releases(id uuid primary key default gen_random_uuid(),product text references products not null,version text not null,platform text not null,format text not null,bytes bigint not null check(bytes>0),sha256 text not null check(sha256 ~ '^[a-f0-9]{64}$'),path text unique not null,notes text,released date default current_date,published boolean default false);
create table customers(id uuid primary key references auth.users,email text,blocked boolean not null default false);
create table orders(id uuid primary key default gen_random_uuid(),owner uuid not null references customers,items text[] not null,currency text not null,amount int,refunded int default 0,payment text unique,session text unique,receipt text,invoice text,created timestamptz default now());
create table licenses(id uuid primary key default gen_random_uuid(),owner uuid references customers not null,product text references products not null,order_id uuid references orders,token text unique default encode(gen_random_bytes(32),'hex'),expires timestamptz,revoked boolean default false,devices int not null,unique(order_id,product));
create unique index trial_once on licenses(owner,product) where order_id is null;
create table activations(license uuid references licenses not null,device text not null,created timestamptz default now(),primary key(license,device));
create table events(id text primary key,created timestamptz default now());
create table downloads(id bigint generated always as identity primary key,owner uuid references customers,release uuid references releases,created timestamptz default now());
create table newsletter(email text primary key,created timestamptz default now());
create table support(id uuid primary key default gen_random_uuid(),email text,message text,status text default 'open',created timestamptz default now());
create table audit(id bigint generated always as identity primary key,actor uuid,action text,created timestamptz default now());
create table limits(bucket text primary key,n int default 1,until_at timestamptz default now()+interval '1 minute');
create table refunds(payment text primary key,amount int);
create table outbox(id uuid primary key references orders, sent boolean default false);
create function throttle(k text) returns boolean language plpgsql as $$
declare hits int;
begin
 delete from limits where until_at<now();
 insert into limits(bucket) values(k) on conflict(bucket) do update set n=limits.n+1 returning n into hits;
 return hits<=40;
end $$;
create function fulfill(evt text,oid uuid,sid text,pid text,total int,cur text,receipt_url text,invoice_url text) returns void language plpgsql as $$
declare o orders;
begin
 perform pg_advisory_xact_lock(hashtext(pid));
 insert into events values(evt) on conflict do nothing;
 if not found then return;end if;
 select * into strict o from orders where id=oid and session=sid and currency=cur for update;
 if o.payment is not null then return;end if;
 update orders set payment=pid,amount=total,receipt=receipt_url,invoice=invoice_url,refunded=coalesce((select amount from refunds where payment=pid),0) where id=oid;
 if exists(select from refunds where payment=pid and amount>=total) then return;end if;
 insert into licenses(owner,product,order_id,devices) select o.owner,id,oid,devices from products where id=any(o.items);
 insert into outbox(id) values(oid);
end $$;
create function refund(pid text,total int) returns void language plpgsql as $$
begin
 perform pg_advisory_xact_lock(hashtext(pid));
 insert into refunds values(pid,total) on conflict(payment) do update set amount=greatest(refunds.amount,total);
 update orders set refunded=greatest(refunded,total) where payment=pid;
 update licenses set revoked=true where order_id in(select id from orders where payment=pid and refunded>=amount);
end $$;
create function authorize_device(uid uuid,keytext text,sku text,dev text,op text) returns uuid language plpgsql as $$
declare l licenses;
begin
 select * into strict l from licenses where owner=uid and token=keytext and product=sku and not revoked and (expires is null or expires>now()) for update;
 if op='deactivate' then delete from activations where license=l.id and device=dev;return l.id;end if;
 if not exists(select from activations where license=l.id and device=dev) then
 if op<>'activate' or (select count(*) from activations where license=l.id)>=l.devices then raise exception 'denied';end if;
 insert into activations(license,device) values(l.id,dev);
 end if;
 return l.id;
end $$;
do $$ declare t text;
begin
 foreach t in array array['products','pages','demos','releases','customers','orders','licenses','activations','events','downloads','newsletter','support','audit','limits','refunds','outbox'] loop
 execute format('alter table %I enable row level security',t);
 execute format('revoke all on %I from anon, authenticated',t);
 execute format('grant all on %I to service_role',t);
 end loop;
end $$;
revoke execute on function throttle,fulfill,refund,authorize_device from public,anon,authenticated;
grant execute on function throttle,fulfill,refund,authorize_device to service_role;
insert into storage.buckets(id,name,public) values('installers','installers',false),('media','media',true);
insert into pages values
('terms','Identify the seller and contact address. Define prices, billing, delivery, dispute handling and applicable law before enabling checkout.'),
('privacy','Describe account, support and payment records, local storage, processors, retention and rights requests. Insert controller details.'),
('eula','Specify licensed users, permitted installations, offline use, transfers, updates and termination.'),
('refunds','Set the support address, request process and applicable consumer rights for digital downloads.');
insert into products(id,name,category,eur,usd,description,image,features,spec,installation,visible) values('curvy','Curvy','Dynamics & saturation','3900',null,'Push the input, shape the compression curve and bring out harmonics in five bands.','/curvy.jpg','{"Input":"Move from clean gain to asymmetric tube clipping.","Saturation":"Drive five bands independently, split at 120 Hz, 500 Hz, 2 kHz and 6.5 kHz.","Curve":"Control how quickly compression builds with input level.","Mix":"Blend the compressed signal with the dry track.","Limiter":"Switch the output limiter with the lamp."}','Mono / stereo · VST3 project for macOS and Windows x64. Logic requires an Audio Unit.','Copy the entire Curvy.vst3 bundle to ~/Library/Audio/Plug-Ins/VST3 on macOS or C:\Program Files\Common Files\VST3 on Windows. Rescan your host.',true);
insert into products(id,name,category,eur,usd,description,features,spec,installation,visible) values('miltiades','MILTIADES','Guitar amplifiers','4900',null,'An experimental guitar combo inspired by the sharp edge of ’90s alternative rock.','{"Drive":"Select the clean or drive channel.","Bright":"Independent brightness switch in the prototype.","Chorus":"Onboard modulation switch in the prototype."}','Experimental Apple Silicon project. Native release validation pending.','Installation guidance will follow a verified release.',true);
commit;
