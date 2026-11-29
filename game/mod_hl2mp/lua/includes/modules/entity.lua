entity={}
function entity.FindByClass(name) return gabe.find(name) end
function entity.IsValid(index) return gabe.valid(index) end
function entity.Spawn(class,x,y,z,model) return gabe.spawn(class,x,y,z,model) end
function entity.Remove(index) return gabe.remove(index) end
player={}
function player.GetAll() return gabe.players() end
function player.GetName(index) return gabe.name(index) end
