#pragma once
#include "WorkspaceManager.h"
#include "EnterpriseTheme.h"

// Shared 16-unit outline vocabulary. Only native paths; no images, fonts,
// animation, textures or audio-thread work. Workspace IDs never change.
namespace pulseui {
inline void drawWorkspaceIcon(juce::Graphics& g,juce::Rectangle<float> bounds,Workspace workspace,juce::Colour colour){
 if(bounds.isEmpty())return;
 juce::Path p;
 auto line=[&](float x,float y,float xx,float yy){p.startNewSubPath(x,y);p.lineTo(xx,yy);};
 auto rect=[&](float x,float y,float w,float h){p.addRoundedRectangle(x,y,w,h,0.8f);};
 auto circle=[&](float x,float y,float r){p.addEllipse(x-r,y-r,r*2,r*2);};
 switch(workspace){
 case Workspace::Dashboard:rect(2,2,5,5);rect(9,2,5,5);rect(2,9,5,5);rect(9,9,5,5);break;
 case Workspace::Recording:line(2,3,14,3);line(2,8,14,8);line(2,13,14,13);rect(3,1.5f,5,3);rect(7,6.5f,6,3);rect(2,11.5f,6,3);break;
 case Workspace::Mixer:line(3,2,3,6);line(3,9,3,14);rect(1.5f,6,3,3);line(8,2,8,10);line(8,13,8,14);rect(6.5f,10,3,3);line(13,2,13,4);line(13,7,13,14);rect(11.5f,4,3,3);break;
 case Workspace::Instruments:rect(1.5f,3,13,10);line(5,3,5,13);line(8,3,8,13);line(11,3,11,13);rect(4.2f,3,1.6f,5);rect(10.2f,3,1.6f,5);break;
 case Workspace::Mastering:circle(8,8,6);circle(8,8,1.6f);p.startNewSubPath(4,7);p.quadraticTo(4.5f,4.5f,7,4);p.startNewSubPath(12,9);p.quadraticTo(11.5f,11.5f,9,12);break;
 case Workspace::Live:circle(8,8,6);p.addTriangle(6,4.8f,11,8,6,11.2f);break;
 case Workspace::Broadcast:circle(8,6,1.2f);line(8,7.2f,5.5f,14);line(8,7.2f,10.5f,14);line(6.5f,11,9.5f,11);p.startNewSubPath(5.5f,3.5f);p.quadraticTo(3,6,5.5f,8.5f);p.startNewSubPath(10.5f,3.5f);p.quadraticTo(13,6,10.5f,8.5f);p.startNewSubPath(3,1.5f);p.quadraticTo(-.5f,6,3,10.5f);p.startNewSubPath(13,1.5f);p.quadraticTo(16.5f,6,13,10.5f);break;
 case Workspace::Setlist:line(2,3,10,3);line(2,7,10,7);line(2,11,6,11);line(11,4,11,12);line(11,4,14,5);circle(9.5f,12,1.5f);break;
 case Workspace::Snapshots:p.startNewSubPath(2,5);p.lineTo(8,2);p.lineTo(14,5);p.lineTo(8,8);p.closeSubPath();p.startNewSubPath(2,8);p.lineTo(8,11);p.lineTo(14,8);p.startNewSubPath(2,11);p.lineTo(8,14);p.lineTo(14,11);break;
 case Workspace::Plugins:line(5,2,5,5);line(11,2,11,5);p.startNewSubPath(3,5);p.lineTo(13,5);p.lineTo(13,8);p.quadraticTo(13,11,8,11);p.quadraticTo(3,11,3,8);p.closeSubPath();line(8,11,8,14);break;
 case Workspace::AI:p.startNewSubPath(7,2);p.lineTo(8.7f,6.3f);p.lineTo(13,8);p.lineTo(8.7f,9.7f);p.lineTo(7,14);p.lineTo(5.3f,9.7f);p.lineTo(1,8);p.lineTo(5.3f,6.3f);p.closeSubPath();line(12.5f,1.5f,12.5f,5);line(10.75f,3.25f,14.25f,3.25f);break;
 case Workspace::Routing:rect(1.5f,6,3.5f,4);rect(11,2,3.5f,4);rect(11,10,3.5f,4);line(5,8,8,8);line(8,4,8,12);line(8,4,11,4);line(8,12,11,12);break;
 case Workspace::AudioDevices:p.startNewSubPath(2,9);p.lineTo(2,7);p.quadraticTo(2,2,8,2);p.quadraticTo(14,2,14,7);p.lineTo(14,9);rect(2,8,3.5f,5);rect(10.5f,8,3.5f,5);break;
 case Workspace::SoundGrid:rect(2,2,5,4);line(4.5f,6,4.5f,9);p.startNewSubPath(4.5f,9);p.quadraticTo(4.5f,13,8,13);p.quadraticTo(11.5f,13,11.5f,9);rect(9,5,5,4);break;
 case Workspace::Analytics:line(2,2,2,14);line(2,14,14,14);p.startNewSubPath(4,11);p.lineTo(7,7);p.lineTo(10,9);p.lineTo(14,3);break;
 case Workspace::Settings:circle(8,8,4.5f);circle(8,8,1.6f);line(8,1,8,3.5f);line(8,12.5f,8,15);line(1,8,3.5f,8);line(12.5f,8,15,8);line(3,3,4.8f,4.8f);line(11.2f,11.2f,13,13);line(3,13,4.8f,11.2f);line(11.2f,4.8f,13,3);break;
 }
 const float size=juce::jmin(bounds.getWidth(),bounds.getHeight()),scale=size/16.f;
 auto transform=juce::AffineTransform::scale(scale).translated(bounds.getCentreX()-size*.5f,bounds.getCentreY()-size*.5f);
 g.setColour(colour);g.strokePath(p,juce::PathStrokeType(1.25f*scale,juce::PathStrokeType::curved,juce::PathStrokeType::rounded),transform);
}
}
