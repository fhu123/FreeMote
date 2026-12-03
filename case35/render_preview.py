import sys, numpy as np, struct
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
def load(p):
    d=open(p,'rb').read(); n=struct.unpack('<I',d[80:84])[0]
    a=np.frombuffer(d[84:84+n*50],dtype=np.dtype([('n','<3f4'),('v','<9f4'),('a','<u2')]))
    return a['v'].reshape(-1,3,3), a['n']
tri,nor=load(sys.argv[1])
fig=plt.figure(figsize=(15,11))
views=[(-90,90,"Vorderseite"),(90,-90,"Innenseite (Fuge)"),(25,-125,"schraeg von innen")]
light=np.array([0.3,-0.5,0.8]);light/=np.linalg.norm(light)
for i,(el,az,t) in enumerate(views):
    ax=fig.add_subplot(1,3,i+1,projection="3d",proj_type="ortho")
    sh=np.clip(np.abs(nor@light),0.15,1)
    col=np.c_[0.95*sh,0.55*sh,0.2*sh,np.ones_like(sh)]
    ax.add_collection3d(Poly3DCollection(tri,facecolors=col,edgecolor='none'))
    ax.set_xlim(-38,38);ax.set_ylim(-181,1);ax.set_zlim(-3,18)
    ax.set_box_aspect((76,182,21),zoom=1.0);ax.view_init(el,az);ax.set_axis_off();ax.set_title(t)
plt.tight_layout();plt.savefig(sys.argv[2],dpi=110,bbox_inches="tight")
