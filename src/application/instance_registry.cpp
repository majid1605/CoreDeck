#include "application/instance_registry.h"
#include <algorithm>
namespace coredeck {
QList<Instance> InstanceRegistry::all()const{return instances_;}
const Instance* InstanceRegistry::find(const QUuid& id)const{const auto it=std::find_if(instances_.cbegin(),instances_.cend(),[&id](const Instance& x){return x.id==id;});return it==instances_.cend()?nullptr:&(*it);}
bool InstanceRegistry::add(const Instance& x,QString* error){
    const auto fail=[error](const QString& m){if(error)*error=m;return false;};
    if(!x.hasValidIdentity())return fail(QStringLiteral("Instance must have a valid ID and non-empty name."));
    if(x.socksPort==0||x.httpPort==0||x.socksPort==x.httpPort||x.socksPort>45535||static_cast<quint32>(x.socksPort)+20000==x.httpPort)return fail(QStringLiteral("SOCKS/HTTP/API ports are invalid or overlap."));
    if(find(x.id))return fail(QStringLiteral("An Instance with this ID already exists."));
    for(const auto& current:instances_){
        if(current.name.compare(x.name.trimmed(),Qt::CaseInsensitive)==0)return fail(QStringLiteral("Instance names must be unique."));
        const quint16 api=static_cast<quint16>(x.socksPort+20000);const quint16 currentApi=current.socksPort<=45535?static_cast<quint16>(current.socksPort+20000):0;
        if(current.socksPort==x.socksPort||current.httpPort==x.socksPort||current.socksPort==x.httpPort||current.httpPort==x.httpPort||current.socksPort==api||current.httpPort==api||currentApi==x.socksPort||currentApi==x.httpPort||currentApi==api)return fail(QStringLiteral("Instance SOCKS, HTTP, and API ports must not overlap."));
    }
    Instance copy=x;copy.name=copy.name.trimmed();instances_.append(copy);return true;
}
bool InstanceRegistry::update(const Instance& x,QString* error){
    auto it=std::find_if(instances_.begin(),instances_.end(),[&x](const Instance& current){return current.id==x.id;});
    if(it==instances_.end()){if(error)*error=QStringLiteral("Instance was not found.");return false;}
    if(!x.hasValidIdentity()||x.socksPort==0||x.httpPort==0||x.socksPort==x.httpPort||x.socksPort>45535||static_cast<quint32>(x.socksPort)+20000==x.httpPort){if(error)*error=QStringLiteral("Invalid Instance identity or non-overlapping SOCKS/HTTP/API ports are required.");return false;}
    for(const auto& current:instances_)if(current.id!=x.id){
        if(current.name.compare(x.name.trimmed(),Qt::CaseInsensitive)==0){if(error)*error=QStringLiteral("Instance names must be unique.");return false;}
        const quint16 api=static_cast<quint16>(x.socksPort+20000);const quint16 currentApi=current.socksPort<=45535?static_cast<quint16>(current.socksPort+20000):0;
        if(current.socksPort==x.socksPort||current.httpPort==x.socksPort||current.socksPort==x.httpPort||current.httpPort==x.httpPort||current.socksPort==api||current.httpPort==api||currentApi==x.socksPort||currentApi==x.httpPort||currentApi==api){if(error)*error=QStringLiteral("Instance SOCKS, HTTP, and API ports must not overlap.");return false;}
    }
    *it=x;it->name=it->name.trimmed();return true;
}
bool InstanceRegistry::remove(const QUuid& id,QString* error){
    const auto it=std::find_if(instances_.begin(),instances_.end(),[&id](const Instance& x){return x.id==id;});
    if(it==instances_.end()){if(error)*error=QStringLiteral("Instance was not found.");return false;}
    if(it->state!=InstanceState::Stopped&&it->state!=InstanceState::Failed){if(error)*error=QStringLiteral("Stop the Instance before removing it.");return false;}
    instances_.erase(it);return true;
}
bool InstanceRegistry::setState(const QUuid& id,InstanceState state,QString* error){
    auto it=std::find_if(instances_.begin(),instances_.end(),[&id](const Instance& x){return x.id==id;});
    if(it==instances_.end()){if(error)*error=QStringLiteral("Instance was not found.");return false;}it->state=state;return true;
}
} // namespace coredeck
